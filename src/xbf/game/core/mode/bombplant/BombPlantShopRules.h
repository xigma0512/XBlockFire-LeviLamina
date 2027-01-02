#pragma once

#include "xbf/game/core/LoadoutManager.h"

// What the bomb plant shop allows. The form (ui/form/shop/BombPlantShop) only shows it.
namespace xbf::game {
class Room;
}

namespace xbf::game::BombPlantShopRules {

// The buying phase, or the time after it (LateShop).
bool canBuy(Player& player);

// The points of the round that is being bought for.
int pointLimit(Room& room);

// One more of this throwable fits (its own limit, the total limit and the points).
bool canAddThrowable(Player& player, ShopProduct const& product, int pointLimit);

// Buys the product, or refunds it when it is `owned`. Does not ask canBuy().
LoadoutError toggle(Player& player, ShopProduct const& product, bool owned, int pointLimit);

} // namespace xbf::game::BombPlantShopRules
