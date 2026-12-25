#pragma once

class Player;

namespace xbf::game::PlayerInventory {

// Removing items together with the guns behind them: a gun whose item is gone must not work any more, wherever a copy of
// the item turns up again. Guns on the ground (DroppedWeapons) are not in an inventory and stay as they are.

// Everything the player carries, also in the off hand, on the cursor and in the crafting grid. Not the armor.
void clear(Player& player);
// The same, but keeps the hotbar: whatever else is hidden must not get into the next round.
void clearOutsideHotbar(Player& player);

// Before a new gun is put into hotbar slot `slot`: the player's guns that belong there end. The one in the slot itself
// is only invalidated, for the caller overwrites it.
void retireGuns(Player& player, int slot);
// The player leaves: the guns end, their items are saved with the player.
void retireAllGuns(Player& player);

} // namespace xbf::game::PlayerInventory
