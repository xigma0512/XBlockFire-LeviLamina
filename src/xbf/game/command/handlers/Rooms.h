#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/command/CommandResult.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game::RoomCommand {

CommandResult settingGamemode(std::string const& gamemode);
CommandResult settingMap(int mapId);
CommandResult forcestart();
CommandResult forcestop();

// Team name for "no choice": the player is put into a team when the match starts.
inline constexpr char const* AUTO_TEAM = "Auto";
// `executor` may be null (non-player origin).
std::optional<CommandResult> selectTeam(Player* executor, std::string const& team);
// The answer says for each player when it takes effect.
CommandResult adminSelectTeam(std::vector<Player*> const& players, std::string const& team);

// register(): registers the xblockfire:* custom commands (idempotent).
void registerCommands();

} // namespace xbf::game::RoomCommand
