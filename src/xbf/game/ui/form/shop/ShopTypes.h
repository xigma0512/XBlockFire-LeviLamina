#pragma once

#include "xbf/game/combat/weapon/actors/Actor.h"

#include <functional>
#include <memory>
#include <string>

namespace xbf::game {

// ui/form/shop/ShopTypes.d.ts
enum class ShopCategoryId { Primary, Secondary, Throwable, Armor };
enum class ArmorTier { None, Light, Heavy };

// Category id strings used as TabbedActionForm tab ids: 'primary' | 'secondary' | 'throwable' | 'armor'.
inline char const* toString(ShopCategoryId category) {
    switch (category) {
    case ShopCategoryId::Primary: return "primary";
    case ShopCategoryId::Secondary: return "secondary";
    case ShopCategoryId::Throwable: return "throwable";
    case ShopCategoryId::Armor: return "armor";
    }
    return "primary";
}
inline ShopCategoryId parseShopCategory(std::string const& s, ShopCategoryId fallback = ShopCategoryId::Secondary) {
    if (s == "primary") return ShopCategoryId::Primary;
    if (s == "secondary") return ShopCategoryId::Secondary;
    if (s == "throwable") return ShopCategoryId::Throwable;
    if (s == "armor") return ShopCategoryId::Armor;
    return fallback;
}

// The TS BaseShopProduct / ItemShopProduct / ArmorShopProduct union is flattened into one struct:
//  - item products (primary/secondary/throwable) use slot, maxAmount and itemActor / itemStackTypeId;
//  - armor products use armorTier.
struct ShopProduct {
    std::string    productId;
    ShopCategoryId category;
    std::string    name;
    int            pointCost = 0;
    std::string    iconPath;

    // ItemShopProduct
    int slot      = 0;
    int maxAmount = 1;
    // `new product.itemActor()`: creates a fresh, registered weapon actor. Empty for plain item products.
    std::function<std::shared_ptr<ItemActor>()> itemActor;
    std::string                                 itemStackTypeId; // empty = undefined

    // ArmorShopProduct
    ArmorTier armorTier = ArmorTier::None;
};
using ItemShopProduct  = ShopProduct;
using ArmorShopProduct = ShopProduct;

// 'none' | 'light' | 'heavy'
inline char const* toString(ArmorTier tier) {
    switch (tier) {
    case ArmorTier::None: return "none";
    case ArmorTier::Light: return "light";
    case ArmorTier::Heavy: return "heavy";
    }
    return "none";
}

} // namespace xbf::game
