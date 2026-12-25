#pragma once

#include "xbf/api/Raycast.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game::GrenadeFlight {

// How a grenade flies. The engine moves it by its velocity in every tick, then the velocity falls by GRAVITY; there is no
// drag. The behavior pack has the same numbers (entities/grenades, "overhand_throw").
inline constexpr double SPEED   = 1.4; // blocks per tick, thrown overhand
inline constexpr double GRAVITY = 0.08;

inline constexpr double OVERHAND_BOUNCE = 0.6, UNDERHAND_BOUNCE = 0.2; // of the speed, for every bounce again

// It flies a little above the crosshair, clearly more in a jump, at the same speed. Less and less towards straight up, so
// that a high throw stays one.
Vec3 tiltedUp(Vec3 const& velocity, bool jumped);

struct Rebound {
    Vec3 position, velocity;
    bool stays; // too slow to go on
};
// It has hit a block with this velocity, for the `bounces`th time.
Rebound rebound(int dimension, BlockHit const& hit, Vec3 const& velocity, int bounces, double bounceFactor);

// Where a grenade is `fuse` ticks after it was thrown overhand from `eye` by somebody who stands still and looks in this
// direction; fuse 0: where it first lands on the ground. nullopt: it does not land in time.
std::optional<Vec3> endOf(int dimension, Vec3 const& eye, Vec3 const& view, int fuse);

} // namespace xbf::game::GrenadeFlight
