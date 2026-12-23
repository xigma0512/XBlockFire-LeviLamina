#include "xbf/game/ui/form/shop/DeathmatchShop.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/form/shop/ShopForm.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::DeathmatchShop {

namespace {

LoadoutError handleProduct(Player& player, ShopProduct const& product) {
    auto before = HotbarManager::getPlayerHotbar(player);
    auto err    = product.category == ShopCategoryId::Primary
                    ? LoadoutManager::setPrimaryFree(player, product.productId)
                    : LoadoutManager::setSecondaryFree(player, product.productId);
    // The new hotbar has no throwables: they are not part of the loadout here. Thrown ones stay away until their
    // cooldown ends.
    if (!err && prop::isAlive(player).value_or(false)) DeathmatchLoadout::returnThrowables(player, before);
    return err;
}

} // namespace

void open(Player& player, bool playOpenSound, bool (*canOpen)(Player&)) {
    if (!canOpen(player)) return;

    if (playOpenSound) ShopForm::playOpenSound(player);

    std::vector<ShopCard> cards;
    for (auto const& product : shopCatalog()) {
        if (!product.isGun()) continue;
        bool        selected = LoadoutManager::isProductSelected(player, product);
        std::string free     = L::translate("shop.card.free");
        if (product.category == ShopCategoryId::Secondary) free += " · " + L::translate(roleKey(product.role));
        cards.push_back(ShopCard{
            .product = &product,
            .state   = selected ? ShopCardState::Owned : ShopCardState::Available,
            .name    = product.name,
            .detail  = selected ? L::translate("shop.card.selected") : free,
        });
    }

    ShopForm::show(
        player,
        ShopLayout::GunsOnly,
        L::translate("shop.deathmatch.header"),
        std::move(cards),
        [canOpen](Player& p, ShopCard const& card) {
            if (!canOpen(p)) return; // the shop time ran out while the form was open

            ShopForm::reportResult(p, handleProduct(p, *card.product));

            scheduler().run([id = idOf(p), canOpen] {
                if (auto* again = findPlayer(id)) open(*again, false, canOpen);
            });
        }
    );
}

} // namespace xbf::game::DeathmatchShop
