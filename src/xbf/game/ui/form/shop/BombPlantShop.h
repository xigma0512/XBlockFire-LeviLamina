#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"

namespace xbf::game {

// ui/form/shop/BombPlantShop.ts (`class Shop`)
namespace Shop {

// Opens the shop; after every purchase attempt the shop reopens itself on the next tick (same tab, no open sound).
void openShop(Player& player, ShopCategoryId tabId = ShopCategoryId::Secondary, bool playOpenSound = true);

} // namespace Shop

} // namespace xbf::game
