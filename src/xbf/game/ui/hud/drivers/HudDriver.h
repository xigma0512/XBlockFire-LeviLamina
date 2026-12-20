#pragma once

#include "xbf/game/util/Targets.h"

#include <string>
#include <vector>

namespace xbf::game {

// ui/hud/drivers/HudDriver.ts: central output multiplexer (chat / title / subtitle / actionbar queues + sidebar).
namespace HudDriver {

void init();
void shutdown();

// Sends "§l§7> " + text to each target (default: all players).
void chat(std::string const& message, Targets const& target = {});
void chat(std::vector<std::string> const& message, Targets const& target = {}); // joined with '\n'

// duration in ticks; category "default" de-duplicates identical text, other categories replace each other.
void pushTitle(Targets const& target, std::string const& text, int duration, std::string const& category = "default");
void pushSubtitle(Targets const& target, std::string const& text, int duration, std::string const& category = "default");
// Last one wins: empties the player's actionbar queue first.
void pushActionbar(Targets const& target, std::string const& text, int duration, std::string const& category = "default");

void setSidebar(std::vector<std::string> const& lines);
void clearSidebar();

} // namespace HudDriver

} // namespace xbf::game
