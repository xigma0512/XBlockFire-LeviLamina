#pragma once

#include "xbf/api/Raycast.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game::GrenadeFlight {

// How a grenade flies. The engine moves it by its velocity in every tick, then the velocity falls by GRAVITY; there is no
// drag. The behavior pack has the same numbers (entities/grenades, "overhand_throw").
//
// The arcs are those of CS:GO (675 units/s, gravity 320 units/s^2, 35.5 units to a block of the maps) at 0.7 of the size,
// flown 1.75 times as fast: chosen in the game.
inline constexpr double SPEED   = 1.165; // blocks per tick, thrown overhand
inline constexpr double GRAVITY = 0.0482;

// The velocity of a grenade that leaves the hand with `thrown` along the view. It flies a little above the crosshair, less
// and less towards straight up. The way the thrower moves over the ground is added; of a jump always the same, whatever
// the moment, so that a throw can be repeated.
Vec3 launched(Vec3 const& thrown, Vec3 const& throwerVelocity, bool jumped);

struct Rebound {
    Vec3 position, velocity;
    bool rests; // it lies on the ground from now on
};
// It has hit a block with this velocity, for the `bounces`th time.
Rebound rebound(int dimension, BlockHit const& hit, Vec3 const& velocity, int bounces);

// When a grenade goes off.
struct Trigger {
    enum class When {
        Fuse,    // so many ticks after the throw
        Rest,    // when it lies still, but not before the fuse
        Landing, // when it first lands on the ground
    };
    When when;
    int  fuse; // ticks
};

struct End {
    Vec3 at;
    int  ticks; // after the throw
};
// Where and when a grenade goes off that is thrown overhand from `eye` by somebody who stands still and looks in this
// direction. nullopt: it does not come to that.
std::optional<End> endOf(int dimension, Vec3 const& eye, Vec3 const& view, Trigger const& trigger);

} // namespace xbf::game::GrenadeFlight
