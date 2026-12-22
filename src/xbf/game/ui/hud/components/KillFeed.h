#pragma once

#include "xbf/api/Server.h"

#include <optional>
#include <string>

namespace xbf::game::KillFeed {

// Kill messages at the top right of every player's screen: the newest at the bottom, each shown for a few seconds.
// Drawn by the resource pack from the boss bar text (ui/hud_screen.json, boss_health_grid), which gives the line another
// background for the killer and for the victim. `killer`: only when the kill counts, not for a teammate.
void push(std::string const& line, PlayerId victim, std::optional<PlayerId> killer = std::nullopt);
void shutdown();

} // namespace xbf::game::KillFeed
