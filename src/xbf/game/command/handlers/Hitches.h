#pragma once

#include "xbf/game/command/CommandResult.h"

namespace xbf::game::HitchCommand {

// xblockfire:debug.hitches: whether the server was the cause when a player says that it just stuttered.
CommandResult listHitches();

void registerCommands();

} // namespace xbf::game::HitchCommand
