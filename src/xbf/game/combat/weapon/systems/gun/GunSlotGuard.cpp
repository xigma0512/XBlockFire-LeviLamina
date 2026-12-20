#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"

#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

namespace xbf::game::GunSlotGuard {

namespace {
TaskId gTask = kNoTask;

void guard(Player& player) {
    bool changed = false;
    for (int slot = 0, n = inventorySize(player); slot < n; ++slot) {
        auto home = homeSlot(getSlot(player, slot));
        if (!home || *home == slot) continue;

        ItemStack gun      = getSlot(player, slot);
        ItemStack occupant = getSlot(player, *home);
        auto      occHome  = homeSlot(occupant);
        if (occHome && *occHome == *home) continue; // its home already holds a gun of that kind: leave it alone

        // swap: whatever sat in the gun's home slot (empty, a misplaced gun, anything) takes the gun's place
        setSlot(player, *home, gun);
        setSlot(player, slot, occupant);
        changed = true;
    }
    if (changed) refreshInventory(player);
}
} // namespace

std::optional<int> homeSlot(ItemStack const& item) {
    if (isEmpty(item)) return std::nullopt;
    auto actor = ActorManager::getActor(item);
    if (!actor || !actor->hasComponent(ComponentId::Gun)) return std::nullopt;
    auto const* product = ShopCatalogLookup::getProduct(actor->typeId);
    if (!product) return std::nullopt;
    return product->slot;
}

void init() {
    gTask = scheduler().runInterval(
        [] {
            if (!WeaponSettings::get().dropKeyReload) return;
            for (auto* player : allPlayers())
                if (player->isAlive()) guard(*player);
        },
        1
    );
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
}

} // namespace xbf::game::GunSlotGuard
