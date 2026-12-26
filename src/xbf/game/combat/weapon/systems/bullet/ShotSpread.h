#pragma once

#include "xbf/game/combat/weapon/GunActor.h"

class Player;

// How far a shot may go astray. Guns with a SprayFan: by the shots before, and whether the shooter is in the air. The others: by
// stance and movement.
namespace xbf::game::ShotSpread {

struct Spread {
    double radians; // in every direction
    double fan = 0; // degrees, on top: the size of the SprayFan
};

void init();
void shutdown();

// Of a shot fired now. `heat`: GunActor::countShot()
[[nodiscard]] Spread of(Player& shooter, GunActor const& gun, double heat);

} // namespace xbf::game::ShotSpread
