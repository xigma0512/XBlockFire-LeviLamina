#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"

#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game::BombPlantShopRules {

bool canBuy(Player& player) {
    return MemberManager::isFighting(player)
        && (gameroom().phases().getPhase().phaseId() == BombPlantPhaseEnum::Buying || LateShop::isOpen(player));
}

int pointLimit() {
    return EquipmentPointManager::getPointLimit(
        gameroom().rules().bombPlant,
        (int)gameroom().variables().number("attacker_score", 0),
        (int)gameroom().variables().number("defender_score", 0)
    );
}

bool canAddThrowable(Player& player, ShopProduct const& product, int pointLimit) {
    return LoadoutManager::getThrowableAmount(player, product.productId) < product.maxAmount
        && LoadoutManager::getThrowableTotal(player) < THROWABLE_TOTAL_LIMIT
        && EconomyManager::canAffordProduct(player, product, pointLimit);
}

LoadoutError toggle(Player& player, ShopProduct const& product, bool owned, int pointLimit) {
    switch (product.category) {
    case ShopCategoryId::Primary:
        if (!owned) return EconomyManager::setPrimary(player, product.productId, pointLimit);
        LoadoutManager::clearPrimary(player);
        return std::nullopt;
    case ShopCategoryId::Secondary:
        return EconomyManager::setSecondary(player, owned ? DEFAULT_SECONDARY : product.productId.c_str(), pointLimit);
    case ShopCategoryId::Armor:
        return EconomyManager::setArmor(player, owned ? ArmorTier::None : product.armorTier, pointLimit);
    case ShopCategoryId::Throwable:
        if (!owned) return EconomyManager::addThrowable(player, product.productId, pointLimit);
        LoadoutManager::removeThrowable(player, product.productId);
        return std::nullopt;
    }
    return std::nullopt;
}

} // namespace xbf::game::BombPlantShopRules
