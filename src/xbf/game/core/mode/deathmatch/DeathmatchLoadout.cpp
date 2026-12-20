#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/ItemManager.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchThrowableRestock.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Config.h"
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
    applyTeamArmor(player);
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

void applyTeamArmor(Player& player) {
    using Item = Config::uncommon_items::Item;

    auto team = MemberManager::getPlayerTeam(player);
    if (team != TeamEnum::Attacker && team != TeamEnum::Defender) return;

    bool attacker = team == TeamEnum::Attacker;
    struct Piece {
        ArmorSlot slot;
        Item      attackerItem;
        Item      defenderItem;
    };
    Piece const pieces[] = {
        {ArmorSlot::Head, Item::attacker_helmet, Item::defender_helmet},
        {ArmorSlot::Chest, Item::attacker_chestplate, Item::defender_chestplate},
        {ArmorSlot::Legs, Item::attacker_leggings, Item::defender_leggings},
        {ArmorSlot::Feet, Item::attacker_boots, Item::defender_boots},
    };
    for (auto const& piece : pieces) {
        // UnCommonItems::getItem logs and returns nullopt when the container/slot is missing: leave the slot as is.
        if (auto item = UnCommonItems::getItem(attacker ? piece.attackerItem : piece.defenderItem)) {
            xbf::setArmor(player, piece.slot, *item);
        }
    }
}

} // namespace xbf::game::DeathmatchLoadout
