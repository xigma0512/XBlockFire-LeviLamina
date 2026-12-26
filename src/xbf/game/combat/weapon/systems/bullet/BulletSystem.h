#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game {

namespace BulletSystem {

// A shot, as it was when the trigger was pulled.
struct Shot {
    Vec3   feet;
    Vec3   eye;
    double offset;       // spread
    double climb = 0;    // degrees above `view`
    Vec3   view{};       // where the player aimed, known a little later (AimSync)
    double waitedMs = 0; // since the trigger
};

// The place of a shot fired now. `spread`: ShotSpread.h, `climb`: Recoil.h
[[nodiscard]] Shot prepare(Player& owner, double spread, double climb);

struct BulletHit {
    PlayerId target; // also a teammate
    double   distance;
};

std::optional<BulletHit> shoot(Player& owner, GunActor const& gunActor, Shot const& shot);

} // namespace BulletSystem

} // namespace xbf::game
