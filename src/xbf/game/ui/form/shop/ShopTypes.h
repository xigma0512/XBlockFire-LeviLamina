#pragma once

#include <string>

namespace xbf::game {

enum class ShopCategoryId { Primary, Secondary, Throwable, Armor };
// Where a gun is good (GunConfigs.cpp). The shop groups the primaries by it.
enum class GunRole { Balanced, Near, Far };
enum class ArmorTier { None, Light, Heavy };

//  - guns (primary/secondary; the product id is the gun id) and throwables use slot and maxAmount;
//  - armor products use armorTier.
struct ShopProduct {
    std::string    productId;
    ShopCategoryId category;
    std::string    name;
    int            pointCost = 0;
    std::string    iconPath;
    GunRole        role = GunRole::Balanced; // guns only

    // items
    int         slot      = 0;
    int         maxAmount = 1;
    std::string itemStackTypeId; // throwables only

    // armor
    ArmorTier armorTier = ArmorTier::None;

    [[nodiscard]] bool isGun() const { return category == ShopCategoryId::Primary || category == ShopCategoryId::Secondary; }
};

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
