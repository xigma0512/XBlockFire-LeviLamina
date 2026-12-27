#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

namespace BulletSystem {

// A shot, as it was when the trigger was pulled.
struct Shot {
    Vec3   feet;
    Vec3   eye;
    double offset;       // spread
    double fan = 0;      // degrees, of the SprayFan
    Vec3   view{};       // where the player aimed, known a little later (AimSync)
    double waitedMs = 0; // since the trigger
};

// The place of a shot fired now. `spread`, `fan`: ShotSpread.h
[[nodiscard]] Shot prepare(Player& owner, double spread, double fan);

void shoot(Player& owner, GunActor const& gunActor, Shot const& shot);

// Degrees from the crosshair up to the middle of a SprayFan of this size: so far the shooter has to pull down.
[[nodiscard]] double middleOfFan(double fan);

} // namespace BulletSystem

} // namespace xbf::game
