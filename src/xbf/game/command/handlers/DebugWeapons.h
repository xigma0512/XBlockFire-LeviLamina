#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/command/CommandResult.h"

#include <string>
#include <vector>

namespace xbf::game::DebugWeaponCommand {

void init(); // the grenades handed out never run out
void shutdown();

// Weapons outside a match, to try models, animations and sounds without starting a round (xblockfire:debug.weapon and
// the test tab of the admin menu). `productId` is a primary / secondary / throwable of the shop catalog.
// Not in a match, nor on the way into one or out of it. The others fail when it is not.
bool          allowed(Player const& player); // not in a match of their room
CommandResult give(std::vector<Player*> const& players, std::string const& productId);
CommandResult clear(std::vector<Player*> const& players);

void registerCommands();

} // namespace xbf::game::DebugWeaponCommand
