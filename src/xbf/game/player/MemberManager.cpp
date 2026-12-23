#include "xbf/game/player/MemberManager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Output.h"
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

#include <unordered_map>

namespace xbf::game::MemberManager {

namespace {
constexpr const char* MEMBER_JOIN_SOUND_ID  = "random.pop";
constexpr const char* MEMBER_LEAVE_SOUND_ID = "random.pop2";

std::unordered_map<PlayerId, TeamEnum> playerTeam;
std::unordered_map<PlayerId, TeamEnum> chosenTeams;
Subs                                   gSubs;
} // namespace

void init() {
    gSubs.add(events::worldLoad(), [] {
        for (auto* player : allPlayers()) joinRoom(*player);
    });

    gSubs.add(events::playerJoin(), [](Player& player) {
        joinRoom(player);
        setupLobbyPlayer(player);
        if (PhaseManager::matchRunning()) {
            PhaseHelpers::spectate(player);
            sendMessage(player, cat(FC::Yellow, L::translate("member.spectating")));
        } else if (gameModeOf(player) == GameMode::Spectator) {
            PhaseHelpers::returnToLobby(player); // left while watching a match that is over now
        }
    });

    gSubs.add(events::playerLeave(), [](Player& player) {
        PlayerId    id   = idOf(player);
        std::string name = nameOf(player);
        scheduler().run([id, name] { leaveRoom(id, name); });
    });
}

void shutdown() {
    gSubs.clear();
    playerTeam.clear();
    chosenTeams.clear();
}

void joinRoom(Player& player) {
    playerTeam[idOf(player)] = TeamEnum::Spectator;
    auto text                = cat(FC::Green, L::translate("member.join", nameOf(player)));
    HudDriver::chat(text, getPlayers());
    Sound::playTo(MEMBER_JOIN_SOUND_ID, getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 1.4f});
}

void leaveRoom(PlayerId id, std::string const& playerName) {
    playerTeam.erase(id);
    chosenTeams.erase(id);
    auto text = cat(FC::Red, L::translate("member.leave", playerName));
    HudDriver::chat(text, getPlayers());
    Sound::playTo(MEMBER_LEAVE_SOUND_ID, getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 0.8f});
}

bool includePlayer(Player const& player) { return playerTeam.contains(idOf(player)); }

bool isFighting(Player const& player) {
    if (!prop::isAlive(player).value_or(false)) return false;
    auto it = playerTeam.find(idOf(player));
    return it != playerTeam.end() && it->second != TeamEnum::Spectator;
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

void setPlayerTeam(Player const& player, TeamEnum team) { playerTeam[idOf(player)] = team; }

TeamEnum getPlayerTeam(Player const& player) {
    auto [it, inserted] = playerTeam.try_emplace(idOf(player), TeamEnum::Spectator);
    return it->second;
}

void chooseTeam(Player const& player, TeamEnum team) { chosenTeams[idOf(player)] = team; }

void clearChosenTeam(Player const& player) { chosenTeams.erase(idOf(player)); }

std::optional<TeamEnum> chosenTeam(Player const& player) {
    auto it = chosenTeams.find(idOf(player));
    return it == chosenTeams.end() ? std::nullopt : std::optional{it->second};
}

void assignTeams() {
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
