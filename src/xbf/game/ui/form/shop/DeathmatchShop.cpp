#include "xbf/game/ui/form/shop/DeathmatchShop.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/ui/form/shop/ShopForm.h"
#include "xbf/game/util/Lang.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::DeathmatchShop {

void open(Player& player, bool playOpenSound) {
    if (DeathmatchShopRules::closedReason(player)) return;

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
        [](Player& p, ShopCard const& card) {
            if (DeathmatchShopRules::closedReason(p)) return; // the shop time ran out while the form was open

            ShopForm::reportResult(p, DeathmatchShopRules::choose(p, *card.product));

            scheduler().run([id = idOf(p)] {
                if (auto* again = findPlayer(id)) open(*again, false);
            });
        }
    );
}

} // namespace xbf::game::DeathmatchShop
