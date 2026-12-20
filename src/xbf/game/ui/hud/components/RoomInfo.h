#pragma once

#include <string>
#include <vector>

namespace xbf::game::RoomInfo {

// ui/hud/components/RoomInfo.ts: map and mode lines.
std::vector<std::string> format(std::string const& mapName, std::string const& gameMode);

} // namespace xbf::game::RoomInfo
