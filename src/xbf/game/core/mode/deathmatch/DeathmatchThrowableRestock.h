#pragma once

#include "xbf/api/Items.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"

#include <vector>

namespace xbf::game {

// modules/core/gamemodes/Deathmatch/DeathmatchThrowableRestock.ts
// Products (with an itemStackTypeId) whose hotbar slot does not hold exactly `maxAmount` of that item.
// An empty ItemStack stands for `undefined`.
std::vector<ShopProduct const*> getDeathmatchThrowableRestocks(
    std::vector<ShopProduct const*> const& products,
    xbf::Hotbar const&                     hotbarItems,
    int                                    maxAmount = 1
);

} // namespace xbf::game
