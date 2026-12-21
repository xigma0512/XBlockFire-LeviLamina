#pragma once

class Player;
class ItemStack;

namespace xbf::game::KnifeSystem {

// Hotbar slot 2 in every mode. A plain locked item (no ItemActor): it has no per-instance state.
inline constexpr const char* KNIFE_ITEM_ID = "xblockfire:knife";

// Right click (item use) attacks the closest enemy in front within WeaponSettings knife.range; holding it keeps
// attacking at knife.attacksPerSecond.
void init();
void shutdown();

bool isKnife(ItemStack const& item);

} // namespace xbf::game::KnifeSystem
