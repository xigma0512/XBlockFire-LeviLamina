#include "xbf/game/player/MemberManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/settings/Ids.h"

namespace xbf::game::DeathmatchLoadout {

void apply(Player& player) {
    PlayerInventory::clear(player);
    LoadoutManager::setArmorFree(player, DeathmatchConfig::ARMOR_TIER);
    LoadoutManager::applyCurrentHotbar(player); // the guns

    auto hotbar     = HotbarManager::getPlayerHotbar(player);
    hotbar.items[2] = makeItem(ItemSpec{.type = ItemIds::Knife, .lockMode = ItemLockMode::LockInSlot});
    hotbar.items[8] = makeItem(ItemSpec{.type = ItemIds::Shop, .lockMode = ItemLockMode::LockInSlot});
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
        hotbar.items[product->slot] = LoadoutManager::createProductItem(*product, MemberManager::roomOf(player));
    }
    HotbarManager::sendHotbar(player, hotbar);
    if (!GunSlotGuard::homeSlot(getSlot(player, selectedSlot(player)))) ItemRaise::itemChanged(player); // guns: done above

    TeamArmor::equip(player);
}

} // namespace xbf::game::DeathmatchLoadout
