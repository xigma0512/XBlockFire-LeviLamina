#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game {

// modules/player/MemberManager.ts
struct PlayerOptions {
    std::optional<TeamEnum> team;
    // Matches only players whose `player:is_alive` dynamic property is explicitly set to this value
    // (an unset property matches neither true nor false, like the strict === in the original).
    std::optional<bool> is_alive;
};

namespace MemberManager {

// Subscribes worldLoad / playerJoin / playerLeave.
void init();
void shutdown();

void joinRoom(Player& player);
// The leaver is already gone: only id and name are available (runs one tick after playerLeave).
void leaveRoom(PlayerId id, std::string const& playerName);

bool includePlayer(Player const& player);

// All online players filtered by team / alive state. Pointers are valid for the current tick only.
std::vector<Player*> getPlayers(PlayerOptions const& options = {});

void     setPlayerTeam(Player const& player, TeamEnum team);
// Lazily registers unknown players as Spectator.
TeamEnum getPlayerTeam(Player const& player);

} // namespace MemberManager

} // namespace xbf::game
