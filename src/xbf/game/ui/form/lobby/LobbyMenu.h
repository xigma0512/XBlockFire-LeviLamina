#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::LobbyMenu {

// Players choose their team there. Admins also get the map, the mode, and pages for players, bots and test weapons.
void open(Player& player);

} // namespace xbf::game::LobbyMenu
