#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::TeamArmor {

// Leather armor dyed in the team's colour, locked in its slots. Cosmetic: the damage reduction comes from the
// loadout's armor tier. Nothing for spectators.
void equip(Player& player);
void remove(Player& player);

} // namespace xbf::game::TeamArmor
