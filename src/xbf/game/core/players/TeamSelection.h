#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <optional>
#include <string>

// Players choose a team, or an admin does it for them: the commands, the lobby menu and the test bots.
namespace xbf::game::TeamSelection {

// When a choice of team counts.
enum class TeamChange { Now, NextLife, Stays, NextMatch };

// Part of the lang keys "command.moved.<key>" and "command.admin_team.<key>".
std::string changeKey(TeamChange change);

// The side on which a player of this team plays the next life: in the overtime the sides change before every round.
TeamEnum sideOfNextLife(TeamEnum team);

// `team` nullopt: no choice, the player is put into a team when the match starts. Tells the player, and everybody when
// it counts at once.
TeamChange apply(Player& player, std::optional<TeamEnum> team, bool byAdmin);

} // namespace xbf::game::TeamSelection
