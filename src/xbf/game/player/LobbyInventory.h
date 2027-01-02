#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

inline constexpr int LOBBY_MENU_SLOT = 8;
inline constexpr int ADMIN_MENU_SLOT = 3; // the only other one that no test weapon needs (ShopCatalog.cpp)
// In the small lobby, which has no test weapons.
inline constexpr int SMALL_MENU_SLOT  = 0;
inline constexpr int LOBBY_ADMIN_SLOT = 8;

// Clears the inventory and gives what opens the menus, locked in their slots: the compass of the game menu, which in the
// small lobby is the list of rooms with quick join. Admins also get the clock of the admin menu.
void setupLobbyPlayer(Player& player);

namespace LobbyInventory {
// While the plugin runs: whoever becomes an admin gets the clock, and whoever is none any more loses it.
void init();
void shutdown();
} // namespace LobbyInventory

} // namespace xbf::game
