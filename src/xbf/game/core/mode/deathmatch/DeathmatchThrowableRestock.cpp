#include "xbf/game/core/mode/deathmatch/DeathmatchThrowableRestock.h"

namespace xbf::game {

std::vector<ShopProduct const*> getDeathmatchThrowableRestocks(
    std::vector<ShopProduct const*> const& products,
    xbf::Hotbar const&                     hotbarItems,
    int                                    maxAmount
) {
    std::vector<ShopProduct const*> out;
    for (auto const* product : products) {
        if (product->itemStackTypeId.empty()) continue;

        // PORT-FIX: a slot outside the hotbar counts as empty instead of reading out of bounds.
        bool inRange = product->slot >= 0 && product->slot < (int)hotbarItems.size();
        auto const* item = inRange ? &hotbarItems[product->slot] : nullptr;
        bool        keep = !item || typeOf(*item) != product->itemStackTypeId || amountOf(*item) != maxAmount;
        if (keep) out.push_back(product);
    }
    return out;
}

} // namespace xbf::game
