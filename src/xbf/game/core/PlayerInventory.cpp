#include "xbf/game/core/PlayerInventory.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"

namespace xbf::game::PlayerInventory {

namespace {
void retire(ItemStack const& item) {
    if (auto actor = ActorManager::getActor(item)) ActorManager::removeActor(actor->uuid);
}
} // namespace

void clear(Player& player) {
    removeItems(player, [](ItemStack const& item, int) {
        retire(item);
        return true;
    });
}

void clearOutsideHotbar(Player& player) {
    removeItems(player, [](ItemStack const& item, int slot) {
        if (slot >= 0 && slot < kHotbarSize) return false;
        retire(item);
        return true;
    });
}

void retireGuns(Player& player, int slot) {
    removeItems(player, [slot](ItemStack const& item, int itemSlot) {
        if (GunSlotGuard::homeSlot(item) != slot) return false;
        retire(item);
        return itemSlot != slot;
    });
}

void retireAllGuns(Player& player) {
    removeItems(player, [](ItemStack const& item, int) {
        retire(item);
        return false;
    });
}

} // namespace xbf::game::PlayerInventory
