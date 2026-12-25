#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"

#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::DeathmatchShopRules {

char const* closedReason(Player& player) {
    auto& phase  = PhaseManager::getPhase();
    bool  action = phase.phaseId() == DeathmatchPhaseEnum::Action;
    // The player fights, but the shop time of this life is over (the shop item stays in the hotbar).
    if (action && !static_cast<DeathmatchActionPhase&>(phase).isShopOpen(idOf(player))) return "deathmatch.shop_closed";

    bool buying = action || phase.phaseId() == DeathmatchPhaseEnum::PreStart;
    return buying && prop::isAlive(player).value_or(false) ? nullptr : "shop.error.not_buying";
}

LoadoutError choose(Player& player, ShopProduct const& product) {
    return product.category == ShopCategoryId::Primary ? LoadoutManager::setPrimaryFree(player, product.productId)
                                                       : LoadoutManager::setSecondaryFree(player, product.productId);
}

} // namespace xbf::game::DeathmatchShopRules
