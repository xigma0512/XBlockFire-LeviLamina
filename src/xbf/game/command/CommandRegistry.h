#pragma once

namespace xbf::game::CommandRegistry {

// command/CommandRegistry.ts: the original registers everything on system.beforeEvents.startup. Natively the
// commands are registered once when the plugin is enabled (the level / command registry already exist).
void init();
void shutdown();

} // namespace xbf::game::CommandRegistry
