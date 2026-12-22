#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// ui/form/shop/BombPlantShop.ts (`class Shop`), reworked into a one-page buy menu.
namespace Shop {

// Click an item to buy it, click an owned (lit) item to refund it. After every click the shop reopens itself on the
// next tick with the new state, as long as the buying phase lasts.
void openShop(Player& player, bool playOpenSound = true);

// The buying phase, or the time after it (LateShop).
bool canBuy(Player& player);

} // namespace Shop

} // namespace xbf::game
