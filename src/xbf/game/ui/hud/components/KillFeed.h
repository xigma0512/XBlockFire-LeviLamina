#pragma once

#include "xbf/api/Server.h"

#include <optional>
#include <string>

namespace xbf::game::KillFeed {

// Kill messages at the top right of every player's screen: the newest at the bottom, each shown for a few seconds.
// Drawn by the resource pack from the boss bar text (ui/hud_screen.json, boss_health_grid), which gives a line a
// brighter background for the players it is about (`victim`, `killer`) and fades it out at the end.
void push(std::string const& line, PlayerId victim, std::optional<PlayerId> killer = std::nullopt);
void shutdown();

} // namespace xbf::game::KillFeed
