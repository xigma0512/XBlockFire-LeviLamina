#include "xbf/game/ui/form/shop/DeathmatchShop.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/form/shop/ShopForm.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::DeathmatchShop {

namespace {

constexpr char const* SHOP_OPEN_SOUND_ID  = "ui.chest_open";
constexpr char const* SHOP_CLOSE_SOUND_ID = "ui.chest_close";
constexpr char const* SHOP_YES_SOUND_ID   = "mob.villager.yes";
constexpr char const* SHOP_NO_SOUND_ID    = "mob.villager.no";

LoadoutError handleProduct(Player& player, ShopProduct const* product) {
    LoadoutError err;
    if (product->category == ShopCategoryId::Primary) err = LoadoutManager::setPrimaryFree(player, product->productId);
    else if (product->category == ShopCategoryId::Secondary)
        err = LoadoutManager::setSecondaryFree(player, product->productId);
    else return std::string("shop.error.product_not_found");
    if (err) return err;

    if (!prop::isAlive(player).value_or(false)) return std::nullopt;
    LoadoutManager::applyCurrentHotbar(player);
    DeathmatchLoadout::restockThrowables(player);
    return std::nullopt;
}

} // namespace

void open(Player& player, bool playOpenSound, std::function<bool()> canOpen) {
    if (!isValid(&player)) return;
    if (canOpen && !canOpen()) return;

    if (playOpenSound) Sound::playTo(SHOP_OPEN_SOUND_ID, player);

    std::vector<ShopCard> cards;
    for (auto const& product : shopCatalog()) {
        if (product.category != ShopCategoryId::Primary && product.category != ShopCategoryId::Secondary) continue;
        bool selected = LoadoutManager::isProductSelected(player, product);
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
        L::translate("shop.title"),
        L::translate("shop.deathmatch.header"),
        cards,
        [canOpen](Player& p, ShopCard const* card) {
            if (!card) {
                Sound::playTo(SHOP_CLOSE_SOUND_ID, p);
                return;
            }
            if (canOpen && !canOpen()) return; // the shop time ran out while the form was open

            if (auto error = handleProduct(p, card->product)) {
                sendMessage(p, cat(FC::Red, L::translate(*error)));
                Sound::playTo(SHOP_NO_SOUND_ID, p);
            } else {
                Sound::playTo(SHOP_YES_SOUND_ID, p);
            }

            scheduler().run([id = idOf(p), canOpen] {
                if (auto* again = findPlayer(id)) open(*again, false, canOpen);
            });
        }
    );
}

} // namespace xbf::game::DeathmatchShop
