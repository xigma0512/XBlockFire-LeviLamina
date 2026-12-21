#pragma once

#include <string>
#include <vector>

namespace xbf::game::PlayerList {

// ui/hud/components/PlayerList.ts: player lines for the sidebar, "[ping] name [kills/deaths/assists]".
std::vector<std::string> format(bool showKDA = false);

} // namespace xbf::game::PlayerList
