#pragma once

#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/player/TeamEnum.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

namespace xbf::game::BotCommand {

// Test bot commands (xblockfire:bot.*). Shared with the lobby menu's bot tab.
RoomCommand::CommandResult addBots(TeamEnum team, int count, std::optional<Vec3> const& pos);
RoomCommand::CommandResult removeBot(std::string const& name);
RoomCommand::CommandResult clearBots();
RoomCommand::CommandResult listBots();

void registerCommands();

} // namespace xbf::game::BotCommand
