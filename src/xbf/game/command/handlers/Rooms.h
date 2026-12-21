#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/core/GameModeEnum.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game::RoomCommand {

// command/handlers/Rooms.ts. Handlers return the `{message, status}` result of the original (status 1 = failure);
// nullopt = the handler returned undefined (no output).
struct CommandResult {
    std::string message;
    int         status = 0;
};

std::optional<CommandResult> settingGamemode(std::string const& gamemode);
std::optional<CommandResult> settingMap(int mapId);
std::optional<CommandResult> forcestart();

// Team name for "no choice": the player is put into a team when the match starts.
inline constexpr char const* AUTO_TEAM = "Auto";
// `executor` may be null (non-player origin).
std::optional<CommandResult> selectTeam(Player* executor, std::string const& team);
std::optional<CommandResult> adminSelectTeam(std::vector<Player*> const& players, std::string const& team);

// register(): registers the xblockfire:* custom commands (idempotent).
void registerCommands();

} // namespace xbf::game::RoomCommand
