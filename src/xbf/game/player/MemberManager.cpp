#include "xbf/game/player/MemberManager.h"

#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/player/LobbyInventory.h"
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
Subs                                   gSubs;
} // namespace

void init() {
    gSubs.add(events::worldLoad(), [] {
        for (auto* player : allPlayers()) joinRoom(*player);
    });

    gSubs.add(events::playerJoin(), [](Player& player) {
        joinRoom(player);
        setupLobbyPlayer(player);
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
}

void joinRoom(Player& player) {
    playerTeam[idOf(player)] = TeamEnum::Spectator;
    auto text                = cat(FC::Green, L::translate("member.join", nameOf(player)));
    HudDriver::chat(text, getPlayers());
    Sound::playTo(MEMBER_JOIN_SOUND_ID, getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 1.4f});
}

void leaveRoom(PlayerId id, std::string const& playerName) {
    playerTeam.erase(id);
    auto text = cat(FC::Red, L::translate("member.leave", playerName));
    HudDriver::chat(text, getPlayers());
    Sound::playTo(MEMBER_LEAVE_SOUND_ID, getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 0.8f});
}

bool includePlayer(Player const& player) { return playerTeam.contains(idOf(player)); }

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

} // namespace xbf::game::MemberManager
