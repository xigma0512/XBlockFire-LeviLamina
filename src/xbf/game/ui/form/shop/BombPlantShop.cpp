#include "xbf/game/ui/form/shop/BombPlantShop.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/form/shop/ShopForm.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::Shop {

namespace {

constexpr char const* DEFAULT_SECONDARY   = "glock17"; // free, always there: what a refunded pistol falls back to
constexpr char const* SHOP_OPEN_SOUND_ID  = "ui.chest_open";
constexpr char const* SHOP_CLOSE_SOUND_ID = "ui.chest_close";
constexpr char const* SHOP_YES_SOUND_ID   = "mob.villager.yes";
constexpr char const* SHOP_NO_SOUND_ID    = "mob.villager.no";

bool isBuyingPhase() { return PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::Buying; }

int getCurrentPointLimit() {
    int attacker = (int)variableNumber("attacker_score", 0);
    int defender = (int)variableNumber("defender_score", 0);
    auto limit   = gameroom().activeMode().getShopPointLimit(attacker, defender);
    return limit ? *limit : EquipmentPointManager::getPointLimit(attacker, defender);
}

// One more of this throwable fits (its own limit, the total limit and the points).
bool canAddThrowable(Player& player, ShopProduct const& product, int pointLimit) {
    return LoadoutManager::getThrowableAmount(player, product.productId) < product.maxAmount
        && LoadoutManager::getThrowableTotal(player) < THROWABLE_TOTAL_LIMIT
        && EconomyManager::canAffordProduct(player, product, pointLimit);
}

ShopCard makeCard(Player& player, ShopProduct const& product, int pointLimit) {
    ShopCard    card{.product = &product, .name = product.name};
    std::string price    = std::to_string(product.pointCost) + "P";
    bool        selected = LoadoutManager::isProductSelected(player, product);

    if (product.category == ShopCategoryId::Throwable) {
        int  amount = LoadoutManager::getThrowableAmount(player, product.productId);
        bool canAdd = canAddThrowable(player, product, pointLimit);
        if (product.maxAmount > 1) card.name += " " + std::to_string(amount) + "/" + std::to_string(product.maxAmount);
        card.state  = selected ? ShopCardState::Owned : canAdd ? ShopCardState::Available : ShopCardState::Unavailable;
        card.detail = !selected ? price : canAdd ? L::translate("shop.card.add", price) : L::translate("shop.card.refund", price);
        return card;
    }

    if (selected) {
        card.state  = ShopCardState::Owned;
        card.detail = product.pointCost > 0 ? L::translate("shop.card.refund", price) : L::translate("shop.card.default");
    } else {
        card.state  = EconomyManager::canAffordProduct(player, product, pointLimit) ? ShopCardState::Available
                                                                                    : ShopCardState::Unavailable;
        card.detail = price;
    }
    return card;
}

// Buys the product, or refunds it when it is already owned. Returns the lang key of the failure, nullopt on success.
LoadoutError toggleProduct(Player& player, ShopProduct const& product, int pointLimit) {
    bool selected = LoadoutManager::isProductSelected(player, product);
    switch (product.category) {
    case ShopCategoryId::Primary:
        if (!selected) return EconomyManager::setPrimary(player, product.productId, pointLimit);
        LoadoutManager::clearPrimary(player);
        return std::nullopt;
    case ShopCategoryId::Secondary:
        return EconomyManager::setSecondary(player, selected ? DEFAULT_SECONDARY : product.productId, pointLimit);
    case ShopCategoryId::Armor:
        return EconomyManager::setArmor(player, selected ? ArmorTier::None : product.armorTier, pointLimit);
    case ShopCategoryId::Throwable:
        // more of it while possible, then the next click refunds them all
        if (!selected || canAddThrowable(player, product, pointLimit)) {
            return EconomyManager::addThrowable(player, product.productId, pointLimit);
        }
        LoadoutManager::getLoadout(player).throwables.erase(product.productId);
        LoadoutManager::applyCurrentHotbar(player);
        return std::nullopt;
    }
    return std::nullopt;
}

void onSelect(Player& player, ShopProduct const* product) {
    if (!product) {
        Sound::playTo(SHOP_CLOSE_SOUND_ID, player);
        return;
    }
    // The form may still be open when the round starts: buying then would hand out fresh ammo mid-round.
    if (!isBuyingPhase()) {
        sendMessage(player, cat(FC::Red, L::translate("shop.error.not_buying")));
        Sound::playTo(SHOP_NO_SOUND_ID, player);
        return;
    }

    if (auto error = toggleProduct(player, *product, getCurrentPointLimit())) {
        sendMessage(player, cat(FC::Red, L::translate(*error)));
        Sound::playTo(SHOP_NO_SOUND_ID, player);
    } else {
        Sound::playTo(SHOP_YES_SOUND_ID, player);
    }

    scheduler().run([id = idOf(player)] {
        auto* again = findPlayer(id);
        if (again && isBuyingPhase()) openShop(*again, false);
    });
}

} // namespace

void openShop(Player& player, bool playOpenSound) {
    if (playOpenSound) Sound::playTo(SHOP_OPEN_SOUND_ID, player);

    int                   pointLimit = getCurrentPointLimit();
    std::vector<ShopCard> cards;
    for (auto const& product : shopCatalog()) {
        if (product.category == ShopCategoryId::Armor && product.armorTier == ArmorTier::None) continue; // = refunded
        cards.push_back(makeCard(player, product, pointLimit));
    }

    ShopForm::show(
        player,
        ShopLayout::Full,
        L::translate("shop.title"),
        L::translate("shop.points", pointLimit - EconomyManager::getUsedPoints(player), pointLimit),
        cards,
        onSelect
    );
}

} // namespace xbf::game::Shop
