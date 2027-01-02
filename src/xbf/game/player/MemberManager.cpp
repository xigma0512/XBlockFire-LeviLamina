#include "xbf/game/player/MemberManager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <set>
#include <unordered_map>
#include <utility>

namespace xbf::game::MemberManager {

namespace {
// All there is to know about one player's team.
struct Member {
    std::string             identity;                   // see identityOf()
    RoomId                  room = kFirstRoom;
    TeamEnum                team = TeamEnum::Spectator; // now
    std::optional<TeamEnum> chosen;                     // outlives the match
    std::optional<TeamEnum> pending;                    // where an admin moves the player with the next life
    bool                    played = false;             // has been in one of the two teams of this match
    bool                    joined = false;             // add() was called: not one registered while connecting
};

std::unordered_map<PlayerId, Member>    members; // online
std::unordered_map<std::string, Member> absent;  // played in a running match and left it, by identity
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

void shufflePlayers(std::vector<Player*>& players) {
    for (size_t i = players.size(); i > 1; --i) {
        size_t j = (size_t)(math::random() * (double)i);
        if (j >= i) j = i - 1;
        std::swap(players[i - 1], players[j]);
    }
}

// Nothing is left of the last match of the room but the choices.
void forgetMatch(RoomId room) {
    std::erase_if(absent, [room](auto const& entry) { return entry.second.room == room; });
    for (auto& [id, member] : members) {
        if (member.room != room) continue;
        member.pending.reset();
        member.played = false;
    }
}
} // namespace

void add(Player const& player, RoomId room) {
    auto  identity  = identityOf(player);
    auto  left      = absent.extract(identity);
    auto& member    = members[idOf(player)];
    // What was decided while the player was still loading (drawn into a team, moved by an admin) stays, also over the
    // record from before leaving.
    bool decided = member.chosen || (teamsDrawn.contains(member.room) && member.played);
    if (!decided) {
        if (left.empty()) member = Member{.room = room};
        else member = std::move(left.mapped());
    } else if (!left.empty()) member.played = true;
    member.identity = std::move(identity);
    member.joined   = true;
}

void remove(PlayerId id) {
    auto member = members.extract(id);
    if (!member.empty() && teamsDrawn.contains(member.mapped().room) && member.mapped().played && !member.mapped().identity.empty())
        absent.insert_or_assign(member.mapped().identity, member.mapped());
}

void clear() {
    members.clear();
    absent.clear();
    teamsDrawn.clear();
}

RoomId roomOf(PlayerId player) {
    auto it = members.find(player);
    return it == members.end() ? kFirstRoom : it->second.room;
}

RoomId roomOf(Player const& player) { return roomOf(idOf(player)); }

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
    auto& member = members[idOf(player)];
    member.team  = team;
    member.pending.reset();
    if (teamsDrawn.contains(member.room) && team != TeamEnum::Spectator) member.played = true;
}

TeamEnum getPlayerTeam(Player const& player) { return members[idOf(player)].team; }

void setPendingTeam(Player const& player, TeamEnum team) { members[idOf(player)].pending = team; }

bool applyPendingTeam(Player const& player) { return applyPending(members[idOf(player)]); }

std::optional<TeamEnum> pendingTeam(Player const& player) { return members[idOf(player)].pending; }

std::vector<Player*> applyPendingTeams(RoomId room) {
    for (auto& [identity, member] : absent)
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
    for (auto& [identity, member] : absent)
        if (member.room == room) switchSide(member);
}

void chooseTeam(Player const& player, TeamEnum team) { members[idOf(player)].chosen = team; }

void clearChosenTeam(Player const& player) { members[idOf(player)].chosen.reset(); }

std::optional<TeamEnum> chosenTeam(Player const& player) {
    auto it = members.find(idOf(player));
    return it == members.end() ? std::nullopt : it->second.chosen;
}

void assignTeams(RoomId room) {
    forgetMatch(room);
    teamsDrawn.insert(room);

    int                  attackers = 0, defenders = 0;
    std::vector<Player*> undecided;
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

    shufflePlayers(undecided);
    for (auto* player : undecided) {
        bool attacker = attackers <= defenders;
        ++(attacker ? attackers : defenders);
        setPlayerTeam(*player, attacker ? TeamEnum::Attacker : TeamEnum::Defender);
        sendMessage(*player, cat(FC::Gold, L::translate(attacker ? "game.assigned.attacker" : "game.assigned.defender")));
    }
}

void restoreChosenTeams(RoomId room) {
    forgetMatch(room);
    teamsDrawn.erase(room);
    for (auto* player : getPlayers(room)) setPlayerTeam(*player, chosenTeam(*player).value_or(TeamEnum::Spectator));
}

StartCheck checkStart(RoomId room) {
    int  attackers = 0, defenders = 0, undecided = 0;
    bool human = false;
    for (auto* player : getPlayers(room)) {
        auto team = chosenTeam(*player);
        if (!team) ++undecided;
        else if (*team == TeamEnum::Attacker) ++attackers;
        else if (*team == TeamEnum::Defender) ++defenders;
        if (team != TeamEnum::Spectator && !isSimulated(*player)) human = true;
    }
    int emptyTeams = (attackers == 0) + (defenders == 0);

    using enum StartCheck::State;
    StartCheck check{.state = Ready, .players = attackers + defenders + undecided, .needed = MatchSettings::get().autoStartPlayers};
    if (!MatchSettings::get().autoStart) check.state = Off;
    else if (check.players < check.needed) check.state = NeedPlayers;
    else if (!human) check.state = NeedHuman;
    else if (undecided < emptyTeams) check.state = NeedBothTeams;
    return check;
}

} // namespace xbf::game::MemberManager
