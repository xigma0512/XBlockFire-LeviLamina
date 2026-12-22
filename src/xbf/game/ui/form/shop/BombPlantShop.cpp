#include "xbf/game/ui/form/shop/BombPlantShop.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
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

    if (selected) {
        card.state  = ShopCardState::Owned;
        card.detail = product.pointCost > 0 ? L::translate("shop.card.refund", price) : L::translate("shop.card.default");
    } else {
        card.state  = EconomyManager::canAffordProduct(player, product, pointLimit) ? ShopCardState::Available
                                                                                    : ShopCardState::Unavailable;
        card.detail = price;
        // the primaries stand under a heading with their role
        if (product.category == ShopCategoryId::Secondary) card.detail += " · " + L::translate(roleKey(product.role));
    }
    return card;
}

// A throwable that can be carried more than once gets one card per piece, so every lit card is one owned piece and
// clicking it refunds that piece, like everything else in the shop. `copy` counts from 1.
ShopCard makeThrowableCard(Player& player, ShopProduct const& product, int copy, int pointLimit) {
    ShopCard    card{.product = &product, .name = product.name};
    std::string price = std::to_string(product.pointCost) + "P";
    if (product.maxAmount > 1) card.name += " " + std::to_string(copy) + "/" + std::to_string(product.maxAmount);

    if (LoadoutManager::getThrowableAmount(player, product.productId) >= copy) {
        card.state  = ShopCardState::Owned;
        card.detail = L::translate("shop.card.refund", price);
    } else if (canAddThrowable(player, product, pointLimit)) {
        card.state  = ShopCardState::Available;
        card.detail = price;
    } else {
        bool full   = LoadoutManager::getThrowableTotal(player) >= THROWABLE_TOTAL_LIMIT;
        card.state  = ShopCardState::Unavailable;
        card.detail = full ? L::translate("shop.card.throwables_full", THROWABLE_TOTAL_LIMIT) : price;
    }
    return card;
}

// Buys the card's product, or refunds it when the card is lit. Returns the lang key of the failure, nullopt on success.
LoadoutError toggleCard(Player& player, ShopCard const& card, int pointLimit) {
    auto const& product  = *card.product;
    bool        selected = card.state == ShopCardState::Owned;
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
        if (!selected) return EconomyManager::addThrowable(player, product.productId, pointLimit);
        LoadoutManager::removeThrowable(player, product.productId);
        return std::nullopt;
    }
    return std::nullopt;
}

void onSelect(Player& player, ShopCard const* card) {
    if (!card) {
        Sound::playTo(SHOP_CLOSE_SOUND_ID, player);
        return;
    }
    // The form may still be open when the shop closes: buying then would hand out fresh ammo mid-round.
    if (!canBuy(player)) {
        sendMessage(player, cat(FC::Red, L::translate("shop.error.not_buying")));
        Sound::playTo(SHOP_NO_SOUND_ID, player);
        return;
    }

    if (auto error = toggleCard(player, *card, getCurrentPointLimit())) {
        sendMessage(player, cat(FC::Red, L::translate(*error)));
        Sound::playTo(SHOP_NO_SOUND_ID, player);
    } else {
        Sound::playTo(SHOP_YES_SOUND_ID, player);
    }

    scheduler().run([id = idOf(player)] {
        auto* again = findPlayer(id);
        if (again && canBuy(*again)) openShop(*again, false);
    });
}

} // namespace

bool canBuy(Player& player) {
    return PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::Buying || LateShop::isOpen(player);
}

void openShop(Player& player, bool playOpenSound) {
    if (playOpenSound) Sound::playTo(SHOP_OPEN_SOUND_ID, player);

    int                   pointLimit = getCurrentPointLimit();
    std::vector<ShopCard> cards;
    for (auto const& product : shopCatalog()) {
        if (product.category == ShopCategoryId::Armor && product.armorTier == ArmorTier::None) continue; // = refunded
        if (product.category == ShopCategoryId::Throwable) {
            for (int copy = 1; copy <= product.maxAmount; ++copy) {
                cards.push_back(makeThrowableCard(player, product, copy, pointLimit));
            }
            continue;
        }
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
