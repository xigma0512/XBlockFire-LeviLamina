#include "xbf/game/ui/form/shop/ShopCatalog.h"

#include "xbf/game/combat/weapon/actors/item/GunActors.h"

namespace xbf::game {

namespace {

template <class T>
ShopProduct gun(
    std::string id,
    ShopCategoryId category,
    GunRole role,
    std::string name,
    int pointCost
) {
    ShopProduct p;
    p.iconPath  = "textures/items/gun/" + id;
    p.productId = std::move(id);
    p.category  = category;
    p.name      = std::move(name);
    p.pointCost = pointCost;
    p.role      = role;
    p.slot      = category == ShopCategoryId::Primary ? 0 : 1;
    p.maxAmount = 1;
    p.itemActor = []() -> std::shared_ptr<ItemActor> { return createGunActor<T>(); };
    return p;
}

ShopProduct throwable(
    std::string id,
    std::string name,
    int pointCost,
    int slot,
    int maxAmount,
    std::string itemStackTypeId,
    std::string iconPath
) {
    ShopProduct p;
    p.productId       = std::move(id);
    p.category        = ShopCategoryId::Throwable;
    p.name            = std::move(name);
    p.pointCost       = pointCost;
    p.slot            = slot;
    p.maxAmount       = maxAmount;
    p.itemStackTypeId = std::move(itemStackTypeId);
    p.iconPath        = std::move(iconPath);
    return p;
}

ShopProduct armor(std::string id, std::string name, int pointCost, ArmorTier tier, std::string iconPath) {
    ShopProduct p;
    p.productId = std::move(id);
    p.category  = ShopCategoryId::Armor;
    p.name      = std::move(name);
    p.pointCost = pointCost;
    p.armorTier = tier;
    p.iconPath  = std::move(iconPath);
    return p;
}

} // namespace

std::vector<ShopProduct> const& shopCatalog() {
    static std::vector<ShopProduct> const catalog = {
        gun<Glock17>("glock17", ShopCategoryId::Secondary, GunRole::Balanced, "Glock17", 0),
        gun<USPS>("usp_s", ShopCategoryId::Secondary, GunRole::Far, "USP-S", 2),
        gun<Skorpion>("skorpion", ShopCategoryId::Secondary, GunRole::Near, "Skorpion", 3),
        gun<SawedOff>("sawed_off", ShopCategoryId::Secondary, GunRole::Near, "Sawed-off", 5),
        gun<Deagle>("deagle", ShopCategoryId::Secondary, GunRole::Far, "Deagle", 4),
        gun<AK47>("ak47", ShopCategoryId::Primary, GunRole::Balanced, "AK47", 14),
        gun<M4A4>("m4a4", ShopCategoryId::Primary, GunRole::Balanced, "M4A4", 14),
        gun<MDR>("mdr", ShopCategoryId::Primary, GunRole::Balanced, "MDR", 14),
        gun<M249>("m249", ShopCategoryId::Primary, GunRole::Balanced, "M249", 17),
        gun<UMP45>("ump45", ShopCategoryId::Primary, GunRole::Near, "UMP45", 11),
        gun<SG200>("sg200", ShopCategoryId::Primary, GunRole::Near, "SG200", 12),
        gun<P90>("p90", ShopCategoryId::Primary, GunRole::Near, "P90", 12),
        gun<SSG08>("ssg08", ShopCategoryId::Primary, GunRole::Far, "SSG 08", 12),
        gun<AWP>("awp", ShopCategoryId::Primary, GunRole::Far, "AWP", 24),
        throwable(
            "smoke_grenade",
            "煙霧彈",
            2,
            4,
            1,
            "xblockfire:smoke_grenade_item",
            "textures/items/grenade/smoke_grenade_item"
        ),
        throwable(
            "flashbang",
            "閃光彈",
            1,
            5,
            2,
            "xblockfire:flashbang_item",
            "textures/items/grenade/flashbang_item"
        ),
        throwable(
            "fragmentation",
            "破片手雷",
            2,
            6,
            1,
            "xblockfire:fragmentation_item",
            "textures/items/grenade/fragmentation_item"
        ),
        throwable(
            "incendiary_grenade",
            "燃燒手雷",
            3,
            7,
            1,
            "xblockfire:incendiary_grenade_item",
            "textures/items/grenade/incendiary_grenade_item"
        ),
        armor("armor_none", "無護甲", 0, ArmorTier::None, "textures/blocks/barrier"),
        armor("armor_light", "輕型護甲(30)", 4, ArmorTier::Light, "textures/items/iron_chestplate"),
        armor("armor_heavy", "重型護甲(45)", 11, ArmorTier::Heavy, "textures/items/diamond_chestplate"),
    };
    return catalog;
}

namespace ShopCatalogLookup {

ShopProduct const* getProduct(std::string const& productId) {
    for (auto const& product : shopCatalog()) {
        if (product.productId == productId) return &product;
    }
    return nullptr;
}

std::vector<ShopProduct const*> getProductsByCategory(ShopCategoryId category) {
    std::vector<ShopProduct const*> out;
    for (auto const& product : shopCatalog()) {
        if (product.category == category) out.push_back(&product);
    }
    return out;
}

ShopProduct const* getArmorProduct(ArmorTier armorTier) {
    for (auto const& product : shopCatalog()) {
        if (product.category == ShopCategoryId::Armor && product.armorTier == armorTier) return &product;
    }
    return nullptr;
}

} // namespace ShopCatalogLookup

} // namespace xbf::game
