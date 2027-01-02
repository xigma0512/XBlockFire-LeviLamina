#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

inline constexpr int LOBBY_MENU_SLOT = 8;
inline constexpr int ADMIN_MENU_SLOT = 3; // the only other one that no test weapon needs (ShopCatalog.cpp)
// In the small lobby, which has no test weapons.
inline constexpr int QUICK_JOIN_SLOT = 0;
inline constexpr int ROOM_LIST_SLOT  = 2;
inline constexpr int LOBBY_ADMIN_SLOT = 8;

// Clears the inventory and gives what opens the menus, locked in their slots: in a room the compass of the lobby menu, in
// the small lobby the quick join and the list of rooms. Admins also get the clock of the admin menu.
void setupLobbyPlayer(Player& player);

namespace LobbyInventory {
// While the plugin runs: whoever becomes an admin gets the clock, and whoever is none any more loses it.
void init();
void shutdown();
} // namespace LobbyInventory

} // namespace xbf::game
