#pragma once

#include <string>
#include <vector>

namespace xbf::game::PlayerList {

// ui/hud/components/PlayerList.ts: formatted player lines for the sidebar.
std::vector<std::string> format(bool showKD = false);

} // namespace xbf::game::PlayerList
