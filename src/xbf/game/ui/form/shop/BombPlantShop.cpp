#include "xbf/game/ui/form/shop/BombPlantShop.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/ui/form/common/TabbedActionForm.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

#include "mc/world/actor/player/Player.h"

#include <array>

namespace xbf::game::Shop {

namespace {

enum class ShopAction { select_product, clear_primary, clear_throwables };

constexpr char const* CLEAR_BUTTON_ICON    = "textures/blocks/barrier";
constexpr char const* SHOP_OPEN_SOUND_ID   = "ui.chest_open";
constexpr char const* SHOP_CLOSE_SOUND_ID  = "ui.chest_close";
constexpr char const* SHOP_YES_SOUND_ID    = "mob.villager.yes";
constexpr char const* SHOP_NO_SOUND_ID     = "mob.villager.no";

// Declaration order of the ShopCategories record.
constexpr std::array<ShopCategoryId, 4> kCategories = {
    ShopCategoryId::Secondary,
    ShopCategoryId::Primary,
    ShopCategoryId::Throwable,
    ShopCategoryId::Armor,
};

int getCurrentPointLimit() {
    int attacker = (int)variableNumber("attacker_score", 0);
    int defender = (int)variableNumber("defender_score", 0);
    auto limit   = gameroom().activeMode().getShopPointLimit(attacker, defender);
    return limit ? *limit : EquipmentPointManager::getPointLimit(attacker, defender);
}

std::string buildBody(Player& player, int pointLimit) {
    auto loadout = LoadoutManager::describeLoadout(player);
    return L::translate(
        "shop.body",
        pointLimit,
        cat(FC::MinecoinGold, std::to_string(pointLimit - EconomyManager::getUsedPoints(player))),
        cat(FC::Green, loadout.primary.empty() ? std::string("無") : loadout.primary),
        cat(FC::Green, loadout.secondary),
        cat(FC::Green, loadout.throwables),
        cat(FC::Green, loadout.armor)
    );
}

std::string getProductName(Player& player, ShopProduct const& product) {
    if (product.category != ShopCategoryId::Throwable) return product.name;
    return product.name + "(" + std::to_string(LoadoutManager::getThrowableAmount(player, product.productId)) + "/" +
           std::to_string(product.maxAmount) + ")";
}

void addProductButton(TabbedActionForm<ShopAction>& form, Player& player, ShopProduct const& product, int pointLimit) {
    std::string name = getProductName(player, product);
    if (LoadoutManager::isProductSelected(player, product)) name = cat(FC::Green, ">", name, "<");
    bool        canAfford  = EconomyManager::canAffordProduct(player, product, pointLimit);
    char const* pointColor = canAfford ? FC::Yellow : FC::Red;
    std::string label      = name + "\n" + pointColor + std::to_string(product.pointCost) + "P";

    form.button(
        toString(product.category),
        {label, product.iconPath, ShopAction::select_product, product.productId}
    );
}

void addPrimaryControls(TabbedActionForm<ShopAction>& form) {
    form.button(
        "primary",
        {cat(FC::Red, L::translate("shop.primary.clear")), CLEAR_BUTTON_ICON, ShopAction::clear_primary, std::nullopt}
    );
}

void addThrowableControls(TabbedActionForm<ShopAction>& form, Player& player) {
    form.button(
        "throwable",
        {cat(FC::Red,
             L::translate("shop.throwable.clear", LoadoutManager::getThrowableTotal(player), THROWABLE_TOTAL_LIMIT)),
         CLEAR_BUTTON_ICON,
         ShopAction::clear_throwables,
         std::nullopt}
    );
}

// Returns the lang key of the failure (LoadoutError), nullopt on success.
LoadoutError handleAction(Player& player, ShopAction action, std::optional<std::string> const& value, int pointLimit) {
    if (action == ShopAction::clear_primary) {
        LoadoutManager::clearPrimary(player);
        return std::nullopt;
    }
    if (action == ShopAction::clear_throwables) {
        LoadoutManager::clearThrowables(player);
        return std::nullopt;
    }

    if (!value || value->empty()) return std::string("shop.error.product_not_found");

    auto const* product = ShopCatalogLookup::getProduct(*value);
    if (!product) return std::string("shop.error.product_not_found");

    switch (product->category) {
    case ShopCategoryId::Primary: return EconomyManager::setPrimary(player, product->productId, pointLimit);
    case ShopCategoryId::Secondary: return EconomyManager::setSecondary(player, product->productId, pointLimit);
    case ShopCategoryId::Throwable: return EconomyManager::addThrowable(player, product->productId, pointLimit);
    case ShopCategoryId::Armor: return EconomyManager::setArmor(player, product->armorTier, pointLimit);
    }
    return std::nullopt;
}

} // namespace

void openShop(Player& player, ShopCategoryId tabId, bool playOpenSound) {
    if (playOpenSound) Sound::playTo(SHOP_OPEN_SOUND_ID, player);

    int  pointLimit = getCurrentPointLimit();
    auto bodyText   = buildBody(player, pointLimit);

    TabbedActionForm<ShopAction> form;
    form.title(L::translate("shop.title"));

    for (auto category : kCategories) form.tab(toString(category), shopCategoryName(category));

    addPrimaryControls(form);
    addThrowableControls(form, player);
    for (auto category : kCategories) {
        for (auto const* product : ShopCatalogLookup::getProductsByCategory(category)) {
            addProductButton(form, player, *product, pointLimit);
        }
    }

    form.body(bodyText);
    form.show(
        player,
        toString(tabId),
        [pointLimit](Player& p, TabbedActionFormResult<ShopAction> const& response) {
            if (response.canceled || !response.action) {
                Sound::playTo(SHOP_CLOSE_SOUND_ID, p);
                return;
            }

            auto error = handleAction(p, *response.action, response.value, pointLimit);
            if (!error) {
                Sound::playTo(SHOP_YES_SOUND_ID, p);
            } else {
                sendMessage(p, cat(FC::Red, L::translate(*error)));
                Sound::playTo(SHOP_NO_SOUND_ID, p);
            }

            PlayerId    id  = idOf(p);
            ShopCategoryId tab = parseShopCategory(response.tabId);
            scheduler().run([id, tab] {
                if (auto* again = findPlayer(id)) openShop(*again, tab, false);
            });
        }
    );
}

} // namespace xbf::game::Shop
