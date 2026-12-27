#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

inline constexpr int LOBBY_MENU_SLOT = 8;
inline constexpr int ADMIN_MENU_SLOT = 3; // the only other one that no test weapon needs (ShopCatalog.cpp)

// Clears the inventory and gives the compass that opens the lobby menu, and to admins the clock of the admin menu. Both
// are locked in their slots.
void setupLobbyPlayer(Player& player);

namespace LobbyInventory {
// While the plugin runs: whoever becomes an admin gets the clock, and whoever is none any more loses it.
void init();
void shutdown();
} // namespace LobbyInventory

} // namespace xbf::game
