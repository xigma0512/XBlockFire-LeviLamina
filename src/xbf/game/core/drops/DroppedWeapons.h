#pragma once

#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

class Player;

namespace xbf::game::DroppedWeapons {

// Weapons left on the ground by dead players (bomb plant only; a deathmatch has HealthPacks.h).
// Each belongs to the room of the dead player: only the players of that room can take it.
//
// - Guns: one per death (the primary, else the secondary, else none), shown by the entity xblockfire:dropped_gun
//   (int property xblockfire:gun_index selects the model). The gun's ItemStack is kept as is, so its GunActor
//   (magazine / reserve ammo) comes back on pickup. Picked up like the C4: attack it. Any team member may take it;
//   a gun already in that slot is swapped onto the ground. Who has no primary gun also takes one, but not a pistol, by
//   walking into it (TouchPickup.h). A picked-up gun lives in the hotbar only (not the loadout), so it lasts until the
//   next round, or until the player buys another gun for that slot.
// - Throwables: vanilla item entities, touch-picked up only while the player can still carry that throwable (shop
//   maxAmount per type and THROWABLE_TOTAL_LIMIT).
void init();
void shutdown();

// Before the dead player's inventory is cleared. `place`: of the death. The gun is thrown from there to `gunSpot`
// (DropScatter.h), each throwable to a place of its own, not onto the gun or the C4 (`c4Spot`). The drops stay until clearAll().
void dropOnDeath(RoomId room, Player& deadPlayer, Vec3 const& place, std::optional<Vec3> const& gunSpot, std::optional<Vec3> const& c4Spot);

// Removes every ground weapon of the room (round reset, game over).
void clearAll(RoomId room);
// Those of all rooms (shutdown).
void clearAll();

} // namespace xbf::game::DroppedWeapons
