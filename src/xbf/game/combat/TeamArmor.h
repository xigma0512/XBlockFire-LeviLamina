#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::TeamArmor {

// Leather armor dyed in the team's colour, locked in its slots. Cosmetic: the damage reduction comes from the
// loadout's armor tier. Nothing for spectators. (The Script API version had to clone it from a chest in the world.)
void equip(Player& player);

} // namespace xbf::game::TeamArmor
