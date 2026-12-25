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
    Vec3   view{};       // where the player aimed, known a little later (AimSync)
    double waitedMs = 0; // since the trigger
};

// The place and the spread of a shot fired now.
[[nodiscard]] Shot prepare(Player& owner, GunActor const& gunActor);

void shoot(Player& owner, GunActor const& gunActor, Shot const& shot);

} // namespace BulletSystem

} // namespace xbf::game
