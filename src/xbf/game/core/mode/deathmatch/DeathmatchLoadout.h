#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

namespace DeathmatchLoadout {

// Replaces everything the player carries: the chosen guns, the knife, one of each throwable and the shop item. Only at
// the start and on every respawn: sending the hotbar again while the trigger is held interrupts the fire.
void apply(Player& player);

} // namespace DeathmatchLoadout

} // namespace xbf::game
