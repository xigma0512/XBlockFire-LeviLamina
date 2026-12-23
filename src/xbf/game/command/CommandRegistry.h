#pragma once

namespace xbf::game::CommandRegistry {

// The commands are registered once when the plugin is enabled (the level / command registry already exist).
void init();
void shutdown();

} // namespace xbf::game::CommandRegistry
