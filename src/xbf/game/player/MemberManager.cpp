#include "xbf/game/player/MemberManager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <set>
#include <unordered_map>
#include <vector>
#include <utility>

namespace xbf::game::MemberManager {

namespace {
// All there is to know about one player's team.
struct Member {
    std::string             identity;                   // see identityOf()
    RoomId                  room = kFirstRoom;
    std::uint64_t           reservedUntil = 0;          // of who is away: the place is kept and counts until this tick
    TeamEnum                team = TeamEnum::Spectator; // now
    std::optional<TeamEnum> chosen;                     // outlives the match
    std::optional<TeamEnum> pending;                    // where an admin moves the player with the next life
    bool                    played = false;             // has been in one of the two teams of this match
    bool                    joined = false;             // add() was called: not one registered while connecting
};

std::unordered_map<PlayerId, Member>    members; // online
// Who left and may come back: one per person and room, newest last. With reservedUntil: disconnected, the place is kept.
// Without: went to another room out of a running match they played in, whose team they get back there.
std::vector<Member>                     absent;
std::set<RoomId>                        teamsDrawn; // the rooms where a match is on

// Of the person, not of the connection. Empty for test bots: a new one of the same name is not the old one.
std::string identityOf(Player const& player) {
    if (isSimulated(player)) return {};
    auto xuid = xuidOf(player);
    return xuid.empty() ? "name:" + nameOf(player) : "xuid:" + xuid;
}

bool applyPending(Member& member) {
    if (!member.pending) return false;
    bool moved  = member.team != *member.pending;
    member.team = *member.pending;
    member.pending.reset();
    return moved;
}

void switchSide(Member& member) {
    if (member.team == TeamEnum::Attacker) member.team = TeamEnum::Defender;
    else if (member.team == TeamEnum::Defender) member.team = TeamEnum::Attacker;
}

bool lobbyOn() { return MatchSettings::get().rooms.lobby; }

// Also registers a player who is not known yet: one who is still connecting.
Member& entry(PlayerId id) {
    auto [it, isNew] = members.try_emplace(id);
    if (isNew) it->second.room = defaultRoom();
    return it->second;
}

// Forgets the places that have not been kept long enough.
void purge() {
    auto now = scheduler().currentTick();
    std::erase_if(absent, [now](Member const& member) { return member.reservedUntil != 0 && member.reservedUntil <= now; });
}

// The person is here (again): no other place is kept any more.
void release(std::string const& identity) {
    if (identity.empty()) return;
    std::erase_if(absent, [&](Member const& member) { return member.identity == identity && !member.played; });
    for (auto& member : absent)
        if (member.identity == identity) member.reservedUntil = 0;
}

template <class T>
void shuffle(std::vector<T>& players) {
    for (size_t i = players.size(); i > 1; --i) {
        size_t j = (size_t)(math::random() * (double)i);
        if (j >= i) j = i - 1;
        std::swap(players[i - 1], players[j]);
    }
}

// Nothing is left of the last match of the room but the choices, and the places that are kept for the disconnected.
void forgetMatch(RoomId room) {
    purge();
    std::erase_if(absent, [room](Member const& member) {
        return member.room == room && (member.reservedUntil == 0 || !lobbyOn());
    });
    for (auto& member : absent) {
        if (member.room != room) continue;
        member.pending.reset();
        member.played = false;
        member.team   = member.chosen.value_or(TeamEnum::Spectator);
    }
    for (auto& [id, member] : members) {
        if (member.room != room) continue;
        member.pending.reset();
        member.played = false;
    }
}

// The newest record of the person, of this room only if one is given.
std::optional<Member> takeAbsent(std::string const& identity, std::optional<RoomId> room, bool reservedOnly = false) {
    purge();
    for (auto it = absent.rbegin(); it != absent.rend(); ++it) {
        if (it->identity != identity || (room && it->room != *room) || (reservedOnly && !it->reservedUntil)) continue;
        Member member = std::move(*it);
        absent.erase(std::next(it).base());
        return member;
    }
    return std::nullopt;
}

// Of who leaves: for coming back. `disconnected`: the place is kept for a while. Without that (the player goes to
// another room) only the team of a running match is remembered.
void keepAbsent(Member member, bool disconnected) {
    if (member.identity.empty() || member.room == kLobbyRoom) return;
    bool played = teamsDrawn.contains(member.room) && member.played;
    if (disconnected) {
        auto ticks = (std::uint64_t)MatchSettings::get().rooms.rejoinSeconds * 20;
        bool waiting = lobbyOn() && !teamsDrawn.contains(member.room) && member.chosen != TeamEnum::Spectator;
        if (ticks == 0 || (!played && !waiting)) return;
        member.reservedUntil = scheduler().currentTick() + ticks;
    } else {
        if (!played) return;
        member.reservedUntil = 0;
    }
    takeAbsent(member.identity, member.room);
    absent.push_back(std::move(member));
}
} // namespace

RoomId defaultRoom() { return lobbyOn() ? kLobbyRoom : kFirstRoom; }

void add(Player const& player, RoomId room) {
    auto  identity  = identityOf(player);
    // Without the small lobby everybody arrives in a room anyway, and also the team of a room left behind comes along.
    auto  left      = identity.empty() ? std::nullopt : takeAbsent(identity, std::nullopt, lobbyOn());
    auto& member    = entry(idOf(player));
    // What was decided while the player was still loading (drawn into a team, moved by an admin) stays, also over the
    // record from before leaving.
    bool decided = member.chosen || (teamsDrawn.contains(member.room) && member.played);
    if (!decided) {
        if (left) member = std::move(*left);
        else member = Member{.room = member.room == defaultRoom() ? room : member.room};
    } else if (left) member.played = true;
    release(identity);
    member.identity      = std::move(identity);
    member.reservedUntil = 0;
    member.joined        = true;
}

void remove(PlayerId id) {
    auto member = members.extract(id);
    if (!member.empty()) keepAbsent(std::move(member.mapped()), true);
}

void move(Player const& player, RoomId room) {
    auto it = members.find(idOf(player));
    if (it == members.end()) return add(player, room);
    Member& member = it->second;
    if (member.room == room) return;
    keepAbsent(member, false);
    auto chosen = member.chosen;
    auto back   = member.identity.empty() ? std::nullopt : takeAbsent(member.identity, room);
    if (back) member = std::move(*back);
    else member = Member{.identity = member.identity, .room = room, .joined = true};
    member.chosen = chosen;
    if (!teamsDrawn.contains(room)) member.team = chosen.value_or(TeamEnum::Spectator);
    member.played = member.played && teamsDrawn.contains(room);
    release(member.identity);
    member.reservedUntil = 0;
}

void forgetRoom(RoomId room) {
    std::erase_if(absent, [room](Member const& member) { return member.room == room; });
    teamsDrawn.erase(room);
}

void clear() {
    members.clear();
    absent.clear();
    teamsDrawn.clear();
}

RoomId roomOf(PlayerId player) {
    auto it = members.find(player);
    return it == members.end() ? defaultRoom() : it->second.room;
}

RoomId roomOf(Player const& player) { return roomOf(idOf(player)); }

bool sameRoom(Player const& a, Player const& b) { return roomOf(a) == roomOf(b); }

bool includePlayer(Player const& player) { return members.contains(idOf(player)); }

bool isFighting(Player const& player) {
    if (!prop::isAlive(player).value_or(false)) return false;
    auto it = members.find(idOf(player));
    return it != members.end() && it->second.team != TeamEnum::Spectator;
}

bool isWatching(Player const& player) {
    auto it = members.find(idOf(player));
    return it != members.end() && it->second.joined && it->second.team == TeamEnum::Spectator;
}

std::vector<Player*> getPlayers(RoomId room, PlayerOptions const& options) {
    auto players = allPlayers();
    std::erase_if(players, [room](Player* p) { return roomOf(*p) != room; });

    if (options.team) {
        std::erase_if(players, [&](Player* p) { return getPlayerTeam(*p) != *options.team; });
    }

    if (options.is_alive) {
        std::erase_if(players, [&](Player* p) {
            auto alive = prop::isAlive(*p);
            return !(alive.has_value() && *alive == *options.is_alive);
        });
    }

    return players;
}

void setPlayerTeam(Player const& player, TeamEnum team) {
    auto& member = entry(idOf(player));
    member.team  = team;
    member.pending.reset();
    if (teamsDrawn.contains(member.room) && team != TeamEnum::Spectator) member.played = true;
}

TeamEnum getPlayerTeam(Player const& player) { return entry(idOf(player)).team; }

void setPendingTeam(Player const& player, TeamEnum team) { entry(idOf(player)).pending = team; }

bool applyPendingTeam(Player const& player) { return applyPending(entry(idOf(player))); }

std::optional<TeamEnum> pendingTeam(Player const& player) { return entry(idOf(player)).pending; }

std::vector<Player*> applyPendingTeams(RoomId room) {
    for (auto& member : absent)
        if (member.room == room) applyPending(member);
    std::vector<Player*> moved;
    for (auto& [id, member] : members) {
        if (member.room != room || !applyPending(member)) continue;
        if (auto* player = findPlayer(id)) moved.push_back(player);
    }
    return moved;
}

void switchSides(RoomId room) {
    for (auto& [id, member] : members)
        if (member.room == room) switchSide(member);
    for (auto& member : absent)
        if (member.room == room) switchSide(member);
}

void chooseTeam(Player const& player, TeamEnum team) { entry(idOf(player)).chosen = team; }

void clearChosenTeam(Player const& player) { entry(idOf(player)).chosen.reset(); }

std::optional<TeamEnum> chosenTeam(Player const& player) {
    auto it = members.find(idOf(player));
    return it == members.end() ? std::nullopt : it->second.chosen;
}

void assignTeams(RoomId room) {
    forgetMatch(room);
    teamsDrawn.insert(room);

    int                  attackers = 0, defenders = 0;
    std::vector<Player*> undecided;
    std::vector<Member*> away; // whose place is kept, without a choice
    for (auto& member : absent) {
        if (member.room != room) continue;
        if (!member.chosen) {
            away.push_back(&member);
            continue;
        }
        member.team   = *member.chosen;
        member.played = member.team != TeamEnum::Spectator;
        if (member.team == TeamEnum::Attacker) ++attackers;
        if (member.team == TeamEnum::Defender) ++defenders;
    }
    for (auto* player : getPlayers(room)) {
        auto team = chosenTeam(*player);
        if (!team) {
            undecided.push_back(player);
            continue;
        }
        setPlayerTeam(*player, *team);
        if (*team == TeamEnum::Attacker) ++attackers;
        if (*team == TeamEnum::Defender) ++defenders;
    }

    shuffle(undecided);
    for (auto* player : undecided) {
        bool attacker = attackers <= defenders;
        ++(attacker ? attackers : defenders);
        setPlayerTeam(*player, attacker ? TeamEnum::Attacker : TeamEnum::Defender);
        sendMessage(*player, cat(FC::Gold, L::translate(attacker ? "game.assigned.attacker" : "game.assigned.defender")));
    }
    shuffle(away);
    for (auto* member : away) {
        bool attacker = attackers <= defenders;
        ++(attacker ? attackers : defenders);
        member->team   = attacker ? TeamEnum::Attacker : TeamEnum::Defender;
        member->played = true;
    }
}

void restoreChosenTeams(RoomId room) {
    forgetMatch(room);
    teamsDrawn.erase(room);
    for (auto* player : getPlayers(room)) setPlayerTeam(*player, chosenTeam(*player).value_or(TeamEnum::Spectator));
}

Headcount people(RoomId room, std::optional<PlayerId> except) {
    Headcount count;
    bool      drawn = teamsDrawn.contains(room);
    auto      add   = [&](Member const& member) {
        auto side = drawn ? std::optional{member.pending.value_or(member.team)} : member.chosen;
        if (!side) ++count.undecided;
        else if (*side == TeamEnum::Attacker) ++count.attackers;
        else if (*side == TeamEnum::Defender) ++count.defenders;
    };
    for (auto* player : getPlayers(room))
        if (!isSimulated(*player) && (!except || idOf(*player) != *except)) add(entry(idOf(*player)));
    purge();
    for (auto const& member : absent)
        if (member.room == room && member.reservedUntil) add(member);
    return count;
}

StartCheck checkStart(RoomId room) {
    auto const& settings = MatchSettings::get();
    int         attackers = 0, defenders = 0, undecided = 0;
    bool        human = false;
    for (auto* player : getPlayers(room)) {
        auto team = chosenTeam(*player);
        if (!team) ++undecided;
        else if (*team == TeamEnum::Attacker) ++attackers;
        else if (*team == TeamEnum::Defender) ++defenders;
        if (team != TeamEnum::Spectator && !isSimulated(*player)) human = true;
    }
    int emptyTeams = (attackers == 0) + (defenders == 0);
    // With bots that fill the teams only people count, and both teams need not have one.
    bool filled  = settings.rooms.autoBots;
    int  players = filled ? people(room).total() : attackers + defenders + undecided;

    using enum StartCheck::State;
    StartCheck check{
        .state   = Ready,
        .players = players,
        .needed  = std::min(settings.rooms.minPlayers, settings.autoStartPlayers),
        .full    = players >= settings.autoStartPlayers,
    };
    if (!settings.autoStart) check.state = Off;
    else if (check.players < check.needed) check.state = NeedPlayers;
    else if (!human) check.state = NeedHuman;
    else if (!filled && undecided < emptyTeams) check.state = NeedBothTeams;
    return check;
}

} // namespace xbf::game::MemberManager
