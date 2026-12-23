#include "xbf/game/player/MemberManager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Output.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/settings/Config.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>

namespace xbf::game::MemberManager {

namespace {
constexpr const char* MEMBER_JOIN_SOUND_ID  = "random.pop";
constexpr const char* MEMBER_LEAVE_SOUND_ID = "random.pop2";

// All there is to know about one player's team.
struct Member {
    std::string             identity;                   // see identityOf()
    TeamEnum                team = TeamEnum::Spectator; // now
    std::optional<TeamEnum> chosen;                     // outlives the match
    std::optional<TeamEnum> pending;                    // where an admin moves the player with the next life
    bool                    played = false;             // has been in one of the two teams of this match
};

std::unordered_map<PlayerId, Member>    members; // online
std::unordered_map<std::string, Member> absent;  // played in the running match and left it, by identity
bool                                    teamsDrawn = false; // a match is on
Subs                                    gSubs;

// Of the person, not of the connection. Empty for test bots: a new one of the same name is not the old one.
std::string identityOf(Player const& player) {
    if (isSimulated(player)) return {};
    auto xuid = xuidOf(player);
    return xuid.empty() ? "name:" + nameOf(player) : "xuid:" + xuid;
}

void joinRoom(Player& player) {
    auto  identity  = identityOf(player);
    auto  left      = absent.extract(identity);
    auto& member    = members[idOf(player)];
    member          = left.empty() ? Member{} : std::move(left.mapped());
    member.identity = std::move(identity);

    auto text = cat(FC::Green, L::translate("member.join", nameOf(player)));
    HudDriver::chat(text, getPlayers());
    Sound::playTo(MEMBER_JOIN_SOUND_ID, getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 1.4f});
}

// The leaver is already gone (one tick after playerLeave).
void leaveRoom(PlayerId id, std::string const& playerName) {
    auto member = members.extract(id);
    if (teamsDrawn && !member.empty() && member.mapped().played && !member.mapped().identity.empty())
        absent.insert_or_assign(member.mapped().identity, member.mapped());

    auto text = cat(FC::Red, L::translate("member.leave", playerName));
    HudDriver::chat(text, getPlayers());
    Sound::playTo(MEMBER_LEAVE_SOUND_ID, getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 0.8f});
}

// What somebody who has just joined a running match is told.
std::string joinHint(Player& player) {
    if (PhaseManager::getPhase().phaseId().ends_with(".gameover")) return L::translate("member.watching");
    auto const& member = members[idOf(player)];
    auto        team   = member.pending.value_or(member.team);
    if (team == TeamEnum::Spectator) return L::translate(member.played ? "member.watching" : "member.spectating");
    bool rounds = gameroom().gameMode() == GameModeEnum::BombPlant;
    return L::translate(rounds ? "member.back.next_round" : "member.back.respawn", L::translate(cat("team.", toString(team))));
}

void enter(Player& player) {
    joinRoom(player);
    if (PhaseManager::matchRunning()) {
        // With a team the next round, or the deathmatch's respawn, brings the player into the fight.
        PhaseHelpers::disarm(player);
        setupLobbyPlayer(player);
        PhaseHelpers::spectate(player);
        sendMessage(player, cat(FC::Yellow, joinHint(player)));
    } else if (isSimulated(player)) {
        PhaseHelpers::resetForLobby(player); // a bot stays where it was put
    } else {
        PhaseHelpers::returnToLobby(player); // may have left in the middle of a match
    }
}

bool applyPending(Member& member) {
    if (!member.pending) return false;
    member.team = *member.pending;
    member.pending.reset();
    return true;
}

void switchSide(Member& member) {
    if (member.team == TeamEnum::Attacker) member.team = TeamEnum::Defender;
    else if (member.team == TeamEnum::Defender) member.team = TeamEnum::Attacker;
}

// Nothing is left of the last match but the choices.
void forgetMatch() {
    absent.clear();
    for (auto& [id, member] : members) {
        member.pending.reset();
        member.played = false;
    }
}
} // namespace

void init() {
    gSubs.add(events::worldLoad(), [] {
        for (auto* player : allPlayers()) enter(*player);
    });

    gSubs.add(events::playerJoin(), enter);

    gSubs.add(events::playerLeave(), [](Player& player) {
        scheduler().run([id = idOf(player), name = nameOf(player)] { leaveRoom(id, name); });
    });
}

void shutdown() {
    gSubs.clear();
    members.clear();
    absent.clear();
    teamsDrawn = false;
}

bool includePlayer(Player const& player) { return members.contains(idOf(player)); }

bool isFighting(Player const& player) {
    if (!prop::isAlive(player).value_or(false)) return false;
    auto it = members.find(idOf(player));
    return it != members.end() && it->second.team != TeamEnum::Spectator;
}

std::vector<Player*> getPlayers(PlayerOptions const& options) {
    auto players = allPlayers();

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
    if (teamsDrawn && team != TeamEnum::Spectator) member.played = true;
}

TeamEnum getPlayerTeam(Player const& player) { return members[idOf(player)].team; }

bool hasPlayed(Player const& player) { return members[idOf(player)].played; }

void setPendingTeam(Player const& player, std::optional<TeamEnum> team) { members[idOf(player)].pending = team; }

bool applyPendingTeam(Player const& player) { return applyPending(members[idOf(player)]); }

std::vector<Player*> applyPendingTeams() {
    for (auto& [identity, member] : absent) applyPending(member);
    std::vector<Player*> moved;
    for (auto& [id, member] : members) {
        if (!applyPending(member)) continue;
        if (auto* player = findPlayer(id)) moved.push_back(player);
    }
    return moved;
}

void switchSides() {
    for (auto& [id, member] : members) switchSide(member);
    for (auto& [identity, member] : absent) switchSide(member);
}

void chooseTeam(Player const& player, TeamEnum team) { members[idOf(player)].chosen = team; }

void clearChosenTeam(Player const& player) { members[idOf(player)].chosen.reset(); }

std::optional<TeamEnum> chosenTeam(Player const& player) {
    auto it = members.find(idOf(player));
    return it == members.end() ? std::nullopt : it->second.chosen;
}

void assignTeams() {
    forgetMatch();
    teamsDrawn = true;

    int                  attackers = 0, defenders = 0;
    std::vector<Player*> undecided;
    for (auto* player : getPlayers()) {
        auto team = chosenTeam(*player);
        if (!team) {
            undecided.push_back(player);
            continue;
        }
        setPlayerTeam(*player, *team);
        if (*team == TeamEnum::Attacker) ++attackers;
        if (*team == TeamEnum::Defender) ++defenders;
    }

    PhaseHelpers::shufflePlayers(undecided);
    for (auto* player : undecided) {
        bool attacker = attackers <= defenders;
        ++(attacker ? attackers : defenders);
        setPlayerTeam(*player, attacker ? TeamEnum::Attacker : TeamEnum::Defender);
        sendMessage(*player, cat(FC::Gold, L::translate(attacker ? "game.assigned.attacker" : "game.assigned.defender")));
    }
}

void restoreChosenTeams() {
    forgetMatch();
    teamsDrawn = false;
    for (auto* player : getPlayers()) setPlayerTeam(*player, chosenTeam(*player).value_or(TeamEnum::Spectator));
}

StartState startState() {
    int attackers = 0, defenders = 0, undecided = 0;
    for (auto* player : getPlayers()) {
        auto team = chosenTeam(*player);
        if (!team) ++undecided;
        else if (*team == TeamEnum::Attacker) ++attackers;
        else if (*team == TeamEnum::Defender) ++defenders;
    }
    if (attackers + defenders + undecided < Config::game::AUTO_START_MIN_PLAYER) return StartState::NeedPlayers;
    int emptyTeams = (attackers == 0) + (defenders == 0);
    return undecided < emptyTeams ? StartState::NeedBothTeams : StartState::Ready;
}

} // namespace xbf::game::MemberManager
