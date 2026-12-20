#include "xbf/game/ui/form/shop/ShopCatalog.h"

#include "xbf/game/combat/weapon/actors/item/GunActors.h"

namespace xbf::game {

char const* shopCategoryName(ShopCategoryId category) {
    switch (category) {
    case ShopCategoryId::Secondary: return "副武器";
    case ShopCategoryId::Primary: return "主武器";
    case ShopCategoryId::Throwable: return "投擲物";
    case ShopCategoryId::Armor: return "護甲";
    }
    return "";
}

namespace {

template <class T>
ShopProduct gun(
    std::string id,
    ShopCategoryId category,
    std::string name,
    int pointCost,
    int slot,
    std::string iconPath
) {
    ShopProduct p;
    p.productId = std::move(id);
    p.category  = category;
    p.name      = std::move(name);
    p.pointCost = pointCost;
    p.slot      = slot;
    p.maxAmount = 1;
    p.itemActor = []() -> std::shared_ptr<ItemActor> { return createGunActor<T>(); };
    p.iconPath  = std::move(iconPath);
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
        gun<Glock17>("glock17", ShopCategoryId::Secondary, "Glock17", 0, 1, "textures/items/gun/glock17"),
        gun<Deagle>("deagle", ShopCategoryId::Secondary, "Deagle", 4, 1, "textures/items/gun/deagle"),
        gun<AK47>("ak47", ShopCategoryId::Primary, "AK47", 8, 0, "textures/items/gun/ak47"),
        gun<M4A4>("m4a4", ShopCategoryId::Primary, "M4A4", 8, 0, "textures/items/gun/m4a4"),
        gun<SG200>("sg200", ShopCategoryId::Primary, "SG200", 6, 0, "textures/items/gun/sg200"),
        gun<P90>("p90", ShopCategoryId::Primary, "P90", 5, 0, "textures/items/gun/p90"),
        gun<AWP>("awp", ShopCategoryId::Primary, "AWP", 12, 0, "textures/items/gun/awp"),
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
            "textures/items/grenade/flashbang_item"
        ),
        throwable(
            "incendiary_grenade",
            "燃燒手雷",
            3,
            7,
            1,
            "xblockfire:incendiary_grenade_item",
            "textures/items/grenade/flashbang_item"
        ),
        armor("armor_none", "無護甲", 0, ArmorTier::None, "textures/blocks/barrier"),
        armor("armor_light", "輕型護甲(30)", 4, ArmorTier::Light, "textures/items/iron_chestplate"),
        armor("armor_heavy", "重型護甲(45)", 8, ArmorTier::Heavy, "textures/items/diamond_chestplate"),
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
