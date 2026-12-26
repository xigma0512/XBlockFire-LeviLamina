#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::LobbyMenu {

// The same for everybody: the own team, next to the map and the mode. What only admins may do is in AdminMenu.
void open(Player& player);

} // namespace xbf::game::LobbyMenu
