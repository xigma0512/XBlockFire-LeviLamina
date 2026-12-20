#pragma once

#include <string>
#include <vector>

namespace xbf::game::DebugInfo {

// ui/hud/components/DebugInfo.ts: performance metric lines if Config.game.DEBUG is enabled.
std::vector<std::string> format();

} // namespace xbf::game::DebugInfo
