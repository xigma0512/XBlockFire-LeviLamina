#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::TeamArmor {

// Leather armor dyed in the team's colour, locked in its slots. The damage reduction comes from the
// loadout's armor tier. The leggings carry Swift Sneak (weapon.json): the client applies it itself, so sneaking gets
// faster without waiting for the server. The resource pack hides its glint. Nothing for spectators.
void equip(Player& player);
void remove(Player& player);

} // namespace xbf::game::TeamArmor
