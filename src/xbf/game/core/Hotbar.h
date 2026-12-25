#pragma once

#include "xbf/api/Items.h"

namespace xbf::game {

inline constexpr int C4_SLOT = 3; // of the carrier; the defenders have the defuser there

// An empty ItemStack means a cleared slot.
struct IHotbar {
    xbf::Hotbar items; // 9 slots
};

namespace HotbarManager {
// A copy of slots 0..8. The C4, which can be moved like the guns, is in its own slot in it: whatever the caller puts
// into another slot does not overwrite it.
IHotbar getPlayerHotbar(Player& player);
// Writes all 9 slots (empty = cleared). Guns go out unlocked: the client never drops a locked item, and the drop key
// reloads.
void sendHotbar(Player& player, IHotbar const& hotbar);
// Re-creates every item (new, fully loaded guns / plain copies of type, amount, name, lore, keepOnDeath, lockMode).
IHotbar& resetItems(IHotbar& hotbar);
} // namespace HotbarManager

namespace HotbarTemplate {
// slot 1 = Glock17, slot 2 = the knife, locked in its slot.
IHotbar initSpawn();
} // namespace HotbarTemplate

} // namespace xbf::game
