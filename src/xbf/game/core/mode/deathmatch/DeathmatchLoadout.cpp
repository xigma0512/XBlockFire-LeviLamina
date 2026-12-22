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

// One of each throwable, where the slot does not hold exactly that. Returns whether anything changed.
bool restock(xbf::Hotbar& items) {
    bool changed = false;
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
        auto& item = items[product->slot];
        if (typeOf(item) == product->itemStackTypeId && amountOf(item) == 1) continue;
        item    = makeItem(ItemSpec{.type = product->itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
        changed = true;
    }
    return changed;
}

} // namespace

void apply(Player& player) {
    clearObjectiveItems(player);
    LoadoutManager::setArmorFree(player, DeathmatchConfig::ARMOR_TIER);
    LoadoutManager::clearThrowables(player); // hands out the guns

    auto hotbar     = HotbarManager::getPlayerHotbar(player);
    hotbar.items[2] = makeItem(ItemSpec{.type = DeathmatchConfig::MELEE_ITEM_ID, .lockMode = ItemLockMode::LockInSlot});
    hotbar.items[8] = makeItem(ItemSpec{.type = SHOP_ITEM_ID, .lockMode = ItemLockMode::LockInSlot});
    restock(hotbar.items);
    HotbarManager::sendHotbar(player, hotbar);

    TeamArmor::equip(player);
}

void restockThrowables(Player& player) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    if (restock(hotbar.items)) HotbarManager::sendHotbar(player, hotbar);
}

void clearShopItem(Player& player) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    if (typeOf(hotbar.items[8]) == SHOP_ITEM_ID) {
        hotbar.items[8] = ItemStack{};
        HotbarManager::sendHotbar(player, hotbar);
    }
}

} // namespace xbf::game::DeathmatchLoadout
