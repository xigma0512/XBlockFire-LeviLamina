#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/command/CommandResult.h"
#include "xbf/game/player/TeamEnum.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

namespace xbf::game::BotCommand {

// Test bot commands (xblockfire:bot.*). Shared with the lobby menu's bot tab.
CommandResult addBots(TeamEnum team, int count, std::optional<Vec3> const& pos);
CommandResult removeBot(std::string const& name);
CommandResult clearBots();
CommandResult listBots();
CommandResult setBotsActive(bool active); // whether they play (BotBrain)

void registerCommands();

} // namespace xbf::game::BotCommand
