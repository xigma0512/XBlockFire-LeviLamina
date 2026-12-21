#pragma once

#include <string>

namespace xbf::game::KillFeed {

// Kill messages at the top right of every player's screen: the newest at the bottom, each shown for a few seconds.
// Drawn by the resource pack from the boss bar text (ui/hud_screen.json, boss_health_grid).
void push(std::string const& line);
void shutdown();

} // namespace xbf::game::KillFeed
