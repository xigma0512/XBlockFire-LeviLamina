#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game {

struct PlayerOptions {
    std::optional<TeamEnum> team;
    // Matches only players whose `player:is_alive` dynamic property is explicitly set to this value
    // (an unset property matches neither true nor false).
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

// A living member of one of the two teams.
bool isFighting(Player const& player);

// All online players filtered by team / alive state. Pointers are valid for the current tick only.
std::vector<Player*> getPlayers(PlayerOptions const& options = {});

// The team in the running match. In the lobby it is the chosen team.
void     setPlayerTeam(Player const& player, TeamEnum team);
// Lazily registers unknown players as Spectator.
TeamEnum getPlayerTeam(Player const& player);

// ---- the team a player (or an admin, for them) chose. It outlives the match, where the sides are switched. ----
// Does not touch the current team.
void                    chooseTeam(Player const& player, TeamEnum team);
void                    clearChosenTeam(Player const& player);
std::optional<TeamEnum> chosenTeam(Player const& player);

// Match start: everybody keeps the chosen team, the others are spread at random so that both teams end up as even as
// possible.
void assignTeams();
// Back in the lobby: everybody has the chosen team again, the others none (Spectator).
void restoreChosenTeams();

enum class StartState { NeedPlayers, NeedBothTeams, Ready };
// Whether the match may start by itself. Players who chose to spectate do not count.
StartState startState();

} // namespace MemberManager

} // namespace xbf::game
