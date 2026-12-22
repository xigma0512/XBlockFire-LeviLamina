#pragma once

#include <string>
#include <vector>

namespace xbf::game::DebugInfo {

// Performance metric lines if Config.game.DEBUG is enabled.
std::vector<std::string> format();

} // namespace xbf::game::DebugInfo
