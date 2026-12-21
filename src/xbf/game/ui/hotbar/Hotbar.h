#pragma once

#include "xbf/api/Items.h"

#include <functional>
#include <optional>

namespace xbf::game {

// ui/hotbar/Hotbar.ts. An empty ItemStack means `undefined` (cleared slot).
struct IHotbar {
    xbf::Hotbar items; // 9 slots
};

// Seams to the weapon layer (ActorManager / Glock17), filled in by the weapon stage on init so this file does not
// depend on combat/weapon:
//  - resetActorItem(item): if `item` is a registered weapon item actor, clone the actor (fresh magazine/state),
//    unregister the old one and return the clone's ItemStack; nullopt when it is not an actor item.
//  - createSpawnSidearm(): `new Glock17().item` for HotbarTemplate::initSpawn (slot 1).
struct HotbarWeaponHooks {
    std::function<std::optional<ItemStack>(ItemStack const&)> resetActorItem;
    std::function<ItemStack()>                                createSpawnSidearm;
    std::function<void(ItemStack&)>                           prepareItem; // applied to every item sent
    // The hotbar was replaced: the item in hand may be another one without a slot change (movement speed).
    std::function<void(Player&)> onHotbarSent;
};
HotbarWeaponHooks& hotbarWeaponHooks();

namespace HotbarManager {
IHotbar  getPlayerHotbar(Player& player);                 // copy of container slots 0..8
void     sendHotbar(Player& player, IHotbar const& hotbar); // writes all 9 slots (empty = cleared)
// Re-creates every item (fresh weapon actors / plain copies of type, amount, name, lore, keepOnDeath, lockMode).
IHotbar& resetItems(IHotbar& hotbar);
} // namespace HotbarManager

namespace HotbarTemplate {
// slot 1 = Glock17 (via hook), slot 2 = xblockfire:knife (KnifeSystem) locked in slot.
IHotbar initSpawn();
} // namespace HotbarTemplate

} // namespace xbf::game
