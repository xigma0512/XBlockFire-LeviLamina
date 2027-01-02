#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <optional>
#include <string>

// Players choose a team, or an admin does it for them: the commands, the lobby menu and the test bots.
namespace xbf::game {
class Room;
}

namespace xbf::game::TeamSelection {

// When a choice of team counts. Refused: not at all, the player has been told why.
enum class TeamChange { Now, NextLife, Stays, NextMatch, Refused };

// Part of the lang keys "command.moved.<key>", "command.switch.<key>" and "command.admin_team.<key>".
std::string changeKey(Room& room, TeamChange change);

// Why this player may not choose this team now: a lang key, nullptr = may. The room is full of people, or the teams
// would get further apart than by two people. Admins may choose anything.
char const* refusal(Player& player, std::optional<TeamEnum> team);

// The team with fewer people, without `except`.
TeamEnum smallerTeam(Room& room, std::optional<PlayerId> except = std::nullopt);

// `team` nullopt: no choice, the player is put into a team when the match starts. Tells the player, and everybody when
// it counts at once.
TeamChange apply(Player& player, std::optional<TeamEnum> team, bool byAdmin);

} // namespace xbf::game::TeamSelection
