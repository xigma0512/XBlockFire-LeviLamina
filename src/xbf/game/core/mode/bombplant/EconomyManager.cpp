#include "xbf/game/core/mode/bombplant/EconomyManager.h"

#include <functional>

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

// Runs `rollback` and returns the no_points error when over the limit.
LoadoutError assertWithinPoints(Player& player, int pointLimit, std::function<void()> const& rollback) {
    if (getUsedPoints(player) <= pointLimit) return std::nullopt;
    rollback();
    return std::string("shop.error.no_points");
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

    for (auto const& [productId, amount] : loadout.throwables.entries()) {
        if (auto const* product = ShopCatalogLookup::getProduct(productId)) usedPoints += product->pointCost * amount;
    }

    return usedPoints;
}

bool canAffordProduct(Player& player, ShopProduct const& product, int pointLimit) {
    return getUsedPoints(player) + getAdditionalPointCost(player, product) <= pointLimit;
}

LoadoutError setPrimary(Player& player, std::string const& productId, int pointLimit) {
    auto& loadout  = LoadoutManager::getLoadout(player);
    auto  previous = loadout.primary;

    if (auto err = LoadoutManager::setPrimaryFree(player, productId)) return err;
    return assertWithinPoints(player, pointLimit, [&] {
        if (previous) LoadoutManager::setPrimaryFree(player, *previous);
        else LoadoutManager::clearPrimary(player);
    });
}

LoadoutError setSecondary(Player& player, std::string const& productId, int pointLimit) {
    auto& loadout  = LoadoutManager::getLoadout(player);
    auto  previous = loadout.secondary;

    if (auto err = LoadoutManager::setSecondaryFree(player, productId)) return err;
    return assertWithinPoints(player, pointLimit, [&] { LoadoutManager::setSecondaryFree(player, previous); });
}

LoadoutError setArmor(Player& player, ArmorTier armorTier, int pointLimit) {
    auto& loadout  = LoadoutManager::getLoadout(player);
    auto  previous = loadout.armorTier;

    if (auto err = LoadoutManager::setArmorFree(player, armorTier)) return err;
    return assertWithinPoints(player, pointLimit, [&] { LoadoutManager::setArmorFree(player, previous); });
}

LoadoutError addThrowable(Player& player, std::string const& productId, int pointLimit) {
    auto const* product = LoadoutManager::requireItemProduct(productId, ShopCategoryId::Throwable);
    if (!product) return std::string("shop.error.product_not_found");

    auto& loadout       = LoadoutManager::getLoadout(player);
    int   currentAmount = loadout.throwables.get(product->productId);
    int   totalAmount   = LoadoutManager::getThrowableTotal(player);

    if (currentAmount >= product->maxAmount) return std::string("shop.error.item_limit_reached");
    if (totalAmount >= THROWABLE_TOTAL_LIMIT) return std::string("shop.error.throwable_total_limit_reached");

    loadout.throwables.set(product->productId, currentAmount + 1);
    if (auto err = assertWithinPoints(player, pointLimit, [&] {
            if (currentAmount == 0) loadout.throwables.erase(product->productId);
            else loadout.throwables.set(product->productId, currentAmount);
        })) {
        return err;
    }
    LoadoutManager::applyCurrentHotbar(player);
    return std::nullopt;
}

bool sanitizeForCurrentRound(Player& player, int pointLimit) {
    if (getUsedPoints(player) <= pointLimit) {
        LoadoutManager::applyCurrentHotbar(player);
        return false;
    }

    LoadoutManager::clearPrimary(player);
    LoadoutManager::clearThrowables(player);
    LoadoutManager::setArmorFree(player, ArmorTier::None);

    auto& loadout   = LoadoutManager::getLoadout(player);
    auto const* secondary = ShopCatalogLookup::getProduct(loadout.secondary);
    if (!secondary || secondary->pointCost > pointLimit) {
        LoadoutManager::setSecondaryFree(player, "glock17");
    }

    LoadoutManager::applyCurrentHotbar(player);
    return true;
}

} // namespace xbf::game::EconomyManager
