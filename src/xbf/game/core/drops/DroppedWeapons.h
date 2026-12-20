#pragma once

#include <optional>

class Player;

namespace xbf::game::DroppedWeapons {

// Weapons left on the ground by dead players.
//
// - Guns: one per death (the primary, else the secondary, else none), shown by the entity xblockfire:dropped_gun
//   (int property xblockfire:gun_index selects the model). The gun's ItemStack is kept as is, so its ItemActor
//   (magazine / reserve ammo) comes back on pickup. Picked up like the C4: attack it. Any team member may take it;
//   a gun already in that slot is swapped onto the ground. A picked-up gun lives in the hotbar only (not the
//   loadout), so it lasts until the next loadout re-application (next round / respawn / shop).
// - Throwables: vanilla item entities, touch-picked up only while the player can still carry that throwable (shop
//   maxAmount per type and THROWABLE_TOTAL_LIMIT; deathmatch restock keeps 1 per type).
void init();
void shutdown();

// Before the dead player's inventory is cleared. despawnTicks: nullopt = stays until clearAll().
void dropOnDeath(Player& deadPlayer, std::optional<int> despawnTicks);

// Removes every ground weapon (round reset, game over, room close).
void clearAll();

} // namespace xbf::game::DroppedWeapons
