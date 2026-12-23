#pragma once

class Player;
class ItemStack;

namespace xbf::game::KnifeSystem {

// Right click (item use) attacks the closest enemy in front within WeaponSettings knife.range; holding it keeps
// attacking at knife.attacksPerSecond.
void init();
void shutdown();

bool isKnife(ItemStack const& item);

} // namespace xbf::game::KnifeSystem
