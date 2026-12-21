#pragma once

#include "xbf/game/combat/weapon/actors/Actor.h"

#include <functional>
#include <memory>
#include <string>

namespace xbf::game {

// ui/form/shop/ShopTypes.d.ts
enum class ShopCategoryId { Primary, Secondary, Throwable, Armor };
// Where a gun is good (GunConfigs.cpp). The shop groups the primaries by it.
enum class GunRole { Balanced, Near, Far };
enum class ArmorTier { None, Light, Heavy };

// The TS BaseShopProduct / ItemShopProduct / ArmorShopProduct union is flattened into one struct:
//  - item products (primary/secondary/throwable) use slot, maxAmount and itemActor / itemStackTypeId;
//  - armor products use armorTier.
struct ShopProduct {
    std::string    productId;
    ShopCategoryId category;
    std::string    name;
    int            pointCost = 0;
    std::string    iconPath;
    GunRole        role = GunRole::Balanced; // guns only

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

// lang key
inline char const* roleKey(GunRole role) {
    switch (role) {
    case GunRole::Near: return "shop.role.near";
    case GunRole::Far: return "shop.role.far";
    case GunRole::Balanced: break;
    }
    return "shop.role.balanced";
}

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
