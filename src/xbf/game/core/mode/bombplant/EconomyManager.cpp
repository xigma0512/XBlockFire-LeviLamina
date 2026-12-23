#include "xbf/game/core/mode/bombplant/EconomyManager.h"

namespace xbf::game::EconomyManager {

namespace {

ShopProduct const* getSelectedProductInCategory(Player& player, ShopProduct const& product) {
    auto& loadout = LoadoutManager::getLoadout(player);

    if (product.category == ShopCategoryId::Primary) {
        return loadout.primary ? ShopCatalogLookup::getProduct(*loadout.primary) : nullptr;
    }
    if (product.category == ShopCategoryId::Secondary) return ShopCatalogLookup::getProduct(loadout.secondary);
    if (product.category == ShopCategoryId::Armor) return ShopCatalogLookup::getArmorProduct(loadout.armorTier);
    return nullptr;
}

int getAdditionalPointCost(Player& player, ShopProduct const& product) {
    if (product.category == ShopCategoryId::Throwable) return product.pointCost;

    auto const* selectedProduct = getSelectedProductInCategory(player, product);
    return product.pointCost - (selectedProduct ? selectedProduct->pointCost : 0);
}

LoadoutError checkAffordable(Player& player, ShopProduct const* product, int pointLimit) {
    if (!product) return std::string("shop.error.product_not_found");
    if (!canAffordProduct(player, *product, pointLimit)) return std::string("shop.error.no_points");
    return std::nullopt;
}

} // namespace

int getUsedPoints(Player& player) {
    auto& loadout    = LoadoutManager::getLoadout(player);
    int   usedPoints = 0;

    if (loadout.primary) {
        if (auto const* product = ShopCatalogLookup::getProduct(*loadout.primary)) usedPoints += product->pointCost;
    }
    if (auto const* product = ShopCatalogLookup::getProduct(loadout.secondary)) usedPoints += product->pointCost;

    if (auto const* armorProduct = ShopCatalogLookup::getArmorProduct(loadout.armorTier)) {
        usedPoints += armorProduct->pointCost;
    }

    for (auto const& [productId, amount] : loadout.throwables) {
        if (auto const* product = ShopCatalogLookup::getProduct(productId)) usedPoints += product->pointCost * amount;
    }

    return usedPoints;
}

bool canAffordProduct(Player& player, ShopProduct const& product, int pointLimit) {
    return getUsedPoints(player) + getAdditionalPointCost(player, product) <= pointLimit;
}

LoadoutError setPrimary(Player& player, std::string const& productId, int pointLimit) {
    auto const* product = LoadoutManager::requireItemProduct(productId, ShopCategoryId::Primary);
    if (auto err = checkAffordable(player, product, pointLimit)) return err;
    return LoadoutManager::setPrimaryFree(player, productId);
}

LoadoutError setSecondary(Player& player, std::string const& productId, int pointLimit) {
    auto const* product = LoadoutManager::requireItemProduct(productId, ShopCategoryId::Secondary);
    if (auto err = checkAffordable(player, product, pointLimit)) return err;
    return LoadoutManager::setSecondaryFree(player, productId);
}

LoadoutError setArmor(Player& player, ArmorTier armorTier, int pointLimit) {
    if (auto err = checkAffordable(player, ShopCatalogLookup::getArmorProduct(armorTier), pointLimit)) return err;
    return LoadoutManager::setArmorFree(player, armorTier);
}

LoadoutError addThrowable(Player& player, std::string const& productId, int pointLimit) {
    auto const* product = LoadoutManager::requireItemProduct(productId, ShopCategoryId::Throwable);
    if (product && LoadoutManager::getThrowableAmount(player, productId) >= product->maxAmount) {
        return std::string("shop.error.item_limit_reached");
    }
    if (product && LoadoutManager::getThrowableTotal(player) >= THROWABLE_TOTAL_LIMIT) {
        return std::string("shop.error.throwable_total_limit_reached");
    }
    if (auto err = checkAffordable(player, product, pointLimit)) return err;

    ++LoadoutManager::getLoadout(player).throwables[productId];
    LoadoutManager::applyCurrentHotbar(player);
    return std::nullopt;
}

bool sanitizeForCurrentRound(Player& player, int pointLimit) {
    bool reset = getUsedPoints(player) > pointLimit;
    if (reset) {
        auto&       loadout   = LoadoutManager::getLoadout(player);
        auto const* secondary = ShopCatalogLookup::getProduct(loadout.secondary);
        bool        keep      = secondary && secondary->pointCost <= pointLimit;
        loadout               = PlayerLoadout{.secondary = keep ? loadout.secondary : DEFAULT_SECONDARY};
    }
    LoadoutManager::applyCurrentHotbar(player);
    return reset;
}

} // namespace xbf::game::EconomyManager
