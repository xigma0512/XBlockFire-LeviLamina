#pragma once

#include "xbf/api/Items.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"

#include <vector>

namespace xbf::game {

// Products (with an itemStackTypeId) whose hotbar slot does not hold exactly `maxAmount` of that item.
// An empty ItemStack stands for an empty slot.
std::vector<ShopProduct const*> getDeathmatchThrowableRestocks(
    std::vector<ShopProduct const*> const& products,
    xbf::Hotbar const&                     hotbarItems,
    int                                    maxAmount = 1
);

} // namespace xbf::game
