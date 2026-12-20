#include "xbf/game/ui/form/shop/DeathmatchShop.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/ui/form/common/TabbedActionForm.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::DeathmatchShop {

namespace {

enum class DeathmatchShopAction { select_product };

constexpr char const* SHOP_OPEN_SOUND_ID  = "ui.chest_open";
constexpr char const* SHOP_CLOSE_SOUND_ID = "ui.chest_close";
constexpr char const* SHOP_YES_SOUND_ID   = "mob.villager.yes";
constexpr char const* SHOP_NO_SOUND_ID    = "mob.villager.no";

std::string buildBody(Player& player) {
    auto loadout = LoadoutManager::describeLoadout(player);
    return cat(
        "---\n",
        FC::White, "Primary: ", FC::Green, loadout.primary, "\n",
        FC::White, "Secondary: ", FC::Green, loadout.secondary, "\n",
        FC::White, "---"
    );
}

void addProductButton(TabbedActionForm<DeathmatchShopAction>& form, Player& player, ShopProduct const& product) {
    std::string selectedName =
        LoadoutManager::isProductSelected(player, product) ? cat(FC::Green, ">", product.name, "<") : product.name;

    form.button(
        toString(product.category),
        {selectedName, product.iconPath, DeathmatchShopAction::select_product, product.productId}
    );
}

LoadoutError handleProduct(Player& player, std::string const& productId) {
    auto const* product = ShopCatalogLookup::getProduct(productId);
    if (!product) return std::string("shop.error.product_not_found");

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

void open(Player& player, ShopCategoryId tabId, bool playOpenSound, std::function<bool()> canOpen) {
    if (!isValid(&player)) return;
    if (canOpen && !canOpen()) return;

    if (playOpenSound) Sound::playTo(SHOP_OPEN_SOUND_ID, player);

    auto bodyText = buildBody(player);

    TabbedActionForm<DeathmatchShopAction> form;
    form.title("Deathmatch Shop");

    form.tab("primary", "Primary");
    form.tab("secondary", "Secondary");

    for (auto category : {ShopCategoryId::Primary, ShopCategoryId::Secondary}) {
        for (auto const* product : ShopCatalogLookup::getProductsByCategory(category)) {
            addProductButton(form, player, *product);
        }
    }

    form.body(bodyText);
    form.show(
        player,
        toString(tabId),
        [canOpen](Player& p, TabbedActionFormResult<DeathmatchShopAction> const& response) {
            if (response.canceled || !response.value || response.value->empty()) {
                Sound::playTo(SHOP_CLOSE_SOUND_ID, p);
                return;
            }

            auto error = handleProduct(p, *response.value);
            if (error) {
                // Original quirk kept: the raw lang key (LoadoutError.message) is sent, untranslated.
                sendMessage(p, cat(FC::Red, *error));
                Sound::playTo(SHOP_NO_SOUND_ID, p);
            } else {
                Sound::playTo(SHOP_YES_SOUND_ID, p);
            }

            PlayerId       id  = idOf(p);
            ShopCategoryId tab = parseShopCategory(response.tabId, ShopCategoryId::Primary);
            scheduler().run([id, tab, canOpen] {
                if (auto* again = findPlayer(id)) open(*again, tab, false, canOpen);
            });
        }
    );
}

} // namespace xbf::game::DeathmatchShop
