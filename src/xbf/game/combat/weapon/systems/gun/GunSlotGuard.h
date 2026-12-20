#pragma once

#include <optional>

class Player;
class ItemStack;

namespace xbf::game::GunSlotGuard {

// With drop key reload (WeaponSettings dropKeyReload) guns are not locked in their slot, so a player can move them
// in the inventory screen. The rest of the game assumes primary = hotbar slot 0 and secondary = slot 1 (loadout,
// shop, round reset only rewrite slots 0..8), so every tick any gun found elsewhere is moved back.
void init();
void shutdown();

// The slot a gun item belongs in (0 primary, 1 secondary), or nullopt when it is not a gun.
std::optional<int> homeSlot(ItemStack const& item);

} // namespace xbf::game::GunSlotGuard
