#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/command/CommandResult.h"

#include <string>
#include <vector>

namespace xbf::game::DebugWeaponCommand {

// Weapons outside a match, to try models, animations and sounds without starting a round (xblockfire:debug.weapon and
// the lobby menu's debug tab). `productId` is a primary / secondary / throwable of the shop catalog.
CommandResult give(std::vector<Player*> const& players, std::string const& productId);
CommandResult clear(std::vector<Player*> const& players);

void registerCommands();

} // namespace xbf::game::DebugWeaponCommand
