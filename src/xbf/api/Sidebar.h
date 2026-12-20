#pragma once

#include <string>
#include <vector>

namespace xbf {

// Global sidebar backed by the real scoreboard (objective `xblockfire_sidebar`).
// Each line is a fake-player participant whose name is the line text; scores order lines
// (first line = highest). Matches HudDriver.setSidebar semantics.
void setSidebar(std::string const& title, std::vector<std::string> const& lines);
void clearSidebar();

} // namespace xbf
