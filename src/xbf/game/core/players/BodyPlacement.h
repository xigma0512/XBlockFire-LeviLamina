#pragma once

#include "mc/deps/core/math/Vec3.h"

class Player;

namespace xbf::game::BodyPlacement {

// Puts a player where the match wants them, with full health. Somebody whose body is still dead comes back at the world
// spawn whenever the client asks for it, and is only then healed and put there once more: for the engine a dead body with
// health is alive, and it may never respawn.
void init();
void shutdown();

void put(Player& player, Vec3 const& pos);

} // namespace xbf::game::BodyPlacement
