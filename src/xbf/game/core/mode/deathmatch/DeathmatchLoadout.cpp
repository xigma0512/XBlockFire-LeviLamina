#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"

namespace xbf::game::DeathmatchLoadout {

namespace {

void clearObjectiveItems(Player& player) {
    int size = xbf::inventorySize(player);
    for (int slot = 0; slot < size; ++slot) {
        auto type = typeOf(xbf::getSlot(player, slot));
        if (type == "xblockfire:c4" || type == "xblockfire:defuser") xbf::clearSlot(player, slot);
    }
}

ItemStack throwableItem(ShopProduct const& product) {
    return makeItem(ItemSpec{.type = product.itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
}

} // namespace

void apply(Player& player) {
    clearObjectiveItems(player);
    LoadoutManager::setArmorFree(player, DeathmatchConfig::ARMOR_TIER);
    LoadoutManager::clearThrowables(player); // hands out the guns

    auto hotbar     = HotbarManager::getPlayerHotbar(player);
    hotbar.items[2] = makeItem(ItemSpec{.type = DeathmatchConfig::MELEE_ITEM_ID, .lockMode = ItemLockMode::LockInSlot});
    hotbar.items[8] = makeItem(ItemSpec{.type = SHOP_ITEM_ID, .lockMode = ItemLockMode::LockInSlot});
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
        hotbar.items[product->slot] = throwableItem(*product);
    }
    HotbarManager::sendHotbar(player, hotbar);

    TeamArmor::equip(player);
}

bool hasThrowable(Player& player, ShopProduct const& product) {
    return typeOf(xbf::getSlot(player, product.slot)) == product.itemStackTypeId;
}

void giveThrowable(Player& player, ShopProduct const& product) {
    auto hotbar                = HotbarManager::getPlayerHotbar(player);
    hotbar.items[product.slot] = throwableItem(product);
    HotbarManager::sendHotbar(player, hotbar);
}

void returnThrowables(Player& player, IHotbar const& before) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
        hotbar.items[product->slot] = before.items[product->slot];
    }
    HotbarManager::sendHotbar(player, hotbar);
}

void clearShopItem(Player& player) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    if (typeOf(hotbar.items[8]) == SHOP_ITEM_ID) {
        hotbar.items[8] = ItemStack{};
        HotbarManager::sendHotbar(player, hotbar);
    }
}

} // namespace xbf::game::DeathmatchLoadout
