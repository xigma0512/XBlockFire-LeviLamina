#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchThrowableRestock.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/util/ItemStackFactory.h"

namespace xbf::game::DeathmatchLoadout {

namespace {

void clearObjectiveItems(Player& player) {
    int size = xbf::inventorySize(player);
    for (int slot = 0; slot < size; ++slot) {
        auto type = typeOf(xbf::getSlot(player, slot));
        if (type == "xblockfire:c4" || type == "xblockfire:defuser") xbf::clearSlot(player, slot);
    }
}

} // namespace

void apply(Player& player) {
    clearObjectiveItems(player);
    LoadoutManager::setArmorFree(player, DeathmatchConfig::ARMOR_TIER);
    LoadoutManager::clearThrowables(player);
    LoadoutManager::applyCurrentHotbar(player);
    applyMeleeItem(player);
    restockThrowables(player);
    applyShopItem(player);
    TeamArmor::equip(player);
}

void applyMeleeItem(Player& player) {
    auto hotbar     = HotbarManager::getPlayerHotbar(player);
    hotbar.items[2] = ItemStackFactory::create(
        ItemStackInfo{.type = DeathmatchConfig::MELEE_ITEM_ID, .lockMode = ItemLockMode::LockInSlot}
    );
    HotbarManager::sendHotbar(player, hotbar);
}

void restockThrowables(Player& player) {
    auto hotbar            = HotbarManager::getPlayerHotbar(player);
    auto throwableProducts = ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable);
    auto restocks          = getDeathmatchThrowableRestocks(throwableProducts, hotbar.items);

    if (restocks.empty()) return;

    for (auto const* product : restocks) {
        if (product->itemStackTypeId.empty()) continue;

        hotbar.items[product->slot] = ItemStackFactory::create(
            ItemStackInfo{.type = product->itemStackTypeId, .amount = 1, .lockMode = ItemLockMode::LockInSlot}
        );
    }

    HotbarManager::sendHotbar(player, hotbar);
}

void applyShopItem(Player& player) {
    auto hotbar     = HotbarManager::getPlayerHotbar(player);
    hotbar.items[8] = ItemStackFactory::create(
        ItemStackInfo{.type = DeathmatchConfig::SHOP_ITEM_ID, .lockMode = ItemLockMode::LockInSlot}
    );
    HotbarManager::sendHotbar(player, hotbar);
}

void clearShopItem(Player& player) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    if (typeOf(hotbar.items[8]) == DeathmatchConfig::SHOP_ITEM_ID) {
        hotbar.items[8] = ItemStack{};
        HotbarManager::sendHotbar(player, hotbar);
    }
}

} // namespace xbf::game::DeathmatchLoadout
