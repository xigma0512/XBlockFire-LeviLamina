#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// modules/player/LobbyInventory.ts
inline constexpr const char* LOBBY_MENU_ITEM_ID = "minecraft:compass";
inline constexpr int         LOBBY_MENU_SLOT    = 8;

// Clears the inventory and gives the "Game Menu" compass in slot 8.
void setupLobbyPlayer(Player& player);

} // namespace xbf::game
