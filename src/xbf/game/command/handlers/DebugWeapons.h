#pragma once

#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"

#include <string>
#include <vector>

namespace xbf::game::DebugWeaponCommand {

// Weapons outside a match, to try models, animations and sounds without starting a round (xblockfire:debug.weapon and
// the lobby menu's debug tab). `productId` is a primary / secondary / throwable of the shop catalog.
RoomCommand::CommandResult give(std::vector<Player*> const& players, std::string const& productId);
RoomCommand::CommandResult clear(std::vector<Player*> const& players);

void registerCommands();

} // namespace xbf::game::DebugWeaponCommand
