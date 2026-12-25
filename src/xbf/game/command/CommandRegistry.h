#pragma once

namespace xbf::game::CommandRegistry {

// The commands are registered every time the plugin is enabled (the level / command registry already exist): LeviLamina
// takes their overloads away when it is disabled, and brings them back only when they are registered again.
void init();
void shutdown();

} // namespace xbf::game::CommandRegistry
