#include "xbf/game/ui/form/shop/BombPlantShop.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/ui/form/shop/ShopForm.h"
#include "xbf/game/util/Lang.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::Shop {

namespace {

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
    } else if (BombPlantShopRules::canAddThrowable(player, product, pointLimit)) {
        card.state  = ShopCardState::Available;
        card.detail = price;
    } else {
        bool full   = LoadoutManager::getThrowableTotal(player) >= THROWABLE_TOTAL_LIMIT;
        card.state  = ShopCardState::Unavailable;
        card.detail = full ? L::translate("shop.card.throwables_full", THROWABLE_TOTAL_LIMIT) : price;
    }
    return card;
}

void onSelect(Player& player, ShopCard const& card) {
    // The form may still be open when the shop closes: buying then would hand out fresh ammo mid-round.
    if (!BombPlantShopRules::canBuy(player)) return ShopForm::reportResult(player, "shop.error.not_buying");

    bool owned = card.state == ShopCardState::Owned;
    ShopForm::reportResult(player, BombPlantShopRules::toggle(player, *card.product, owned, BombPlantShopRules::pointLimit()));

    scheduler().run([id = idOf(player)] {
        auto* again = findPlayer(id);
        if (again && BombPlantShopRules::canBuy(*again)) openShop(*again, false);
    });
}

} // namespace

void openShop(Player& player, bool playOpenSound) {
    if (playOpenSound) ShopForm::playOpenSound(player);

    int                   pointLimit = BombPlantShopRules::pointLimit();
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
        L::translate("shop.points", pointLimit - EconomyManager::getUsedPoints(player), pointLimit),
        std::move(cards),
        onSelect
    );
}

} // namespace xbf::game::Shop
