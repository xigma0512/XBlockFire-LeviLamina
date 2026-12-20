#pragma once

namespace xbf::game {

// Registers every game module (event subscriptions, commands, systems). Called once on enable.
void init();
// Tears down state on disable.
void shutdown();

} // namespace xbf::game
