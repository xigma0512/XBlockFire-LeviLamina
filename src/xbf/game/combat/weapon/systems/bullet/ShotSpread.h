#pragma once

#include "xbf/game/combat/weapon/GunActor.h"

class Player;

// How far a shot may go astray. Guns with a SprayFan: by the shots before, and whether the shooter is in the air. The others: by
// stance and movement.
namespace xbf::game::ShotSpread {

struct Spread {
    double radians;       // in every direction
    double fan   = 0;     // degrees, on top: the size of the SprayFan
    bool   inAir = false; // that is why
};

void init();
void shutdown();

// Of a shot fired now.
[[nodiscard]] Spread of(Player& shooter, GunActor const& gun, GunActor::SprayShot const& shot);

} // namespace xbf::game::ShotSpread
