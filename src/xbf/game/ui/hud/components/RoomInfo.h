#pragma once

#include <string>
#include <vector>

namespace xbf::game::RoomInfo {

// Map and mode lines.
std::vector<std::string> format(std::string const& mapName, std::string const& gameMode);

} // namespace xbf::game::RoomInfo
