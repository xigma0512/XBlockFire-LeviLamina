#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"

#include "xbf/api/Math.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace xbf::game::GrenadeFlight {

namespace {
constexpr double TILT        = 10;    // degrees above the crosshair, for a level throw
constexpr double MOVEMENT    = 2.19;  // of the thrower's own speed
constexpr double JUMP        = 0.478; // blocks per tick upwards
constexpr double BOUNCE      = 0.45;  // of the speed is left, in every direction
constexpr double SLOWEST     = 0.066; // blocks per tick: slower off the ground than that, it stays there
constexpr int    MAX_BOUNCES = 20;
constexpr double PUSH        = 0.1;   // off the face that was hit

Vec3 normalOf(BlockFace face) {
    switch (face) {
    case BlockFace::Down: return math::v3(0, -1, 0);
    case BlockFace::Up: return math::v3(0, 1, 0);
    case BlockFace::North: return math::v3(0, 0, -1);
    case BlockFace::South: return math::v3(0, 0, 1);
    case BlockFace::West: return math::v3(-1, 0, 0);
    default: return math::v3(1, 0, 0); // East
    }
}

Vec3 mirrored(Vec3 v, BlockFace face) {
    switch (face) {
    case BlockFace::Down:
    case BlockFace::Up: v.y = -v.y; break;
    case BlockFace::North:
    case BlockFace::South: v.z = -v.z; break;
    default: v.x = -v.x; // West / East
    }
    return v;
}

// The engine still moves the projectile by its new velocity in the tick of the hit, without another collision check: in
// a corner that step would carry it through the next block. Mirrors the velocity at every block in the way as well.
Vec3 keepStepClear(int dimension, Vec3 const& from, Vec3 velocity) {
    constexpr double MARGIN = 0.05; // stay a little off the surface
    for (int i = 0; i < 3; ++i) {
        double step = math::length(velocity);
        if (step <= 0) return velocity;
        auto hit = getBlockFromRay(dimension, from, velocity, (float)(step + MARGIN));
        if (!hit) return velocity;
        velocity = mirrored(velocity, hit->face);
    }
    return math::v3(0, 0, 0); // no way out in this tick: let it drop from here
}

Vec3 tiltedUp(Vec3 const& v) {
    double level = std::hypot(v.x, v.z), speed = math::length(v);
    if (level < 1e-3) return v;
    constexpr double RIGHT_ANGLE = std::numbers::pi / 2;
    double           pitch       = std::atan2(v.y, level);
    pitch += TILT / 90.0 * (RIGHT_ANGLE - std::abs(pitch));
    double flat = speed * std::cos(pitch) / level;
    return math::v3(v.x * flat, speed * std::sin(pitch), v.z * flat);
}
} // namespace

Vec3 launched(Vec3 const& thrown, Vec3 const& throwerVelocity, bool jumped) {
    Vec3 own = math::v3(throwerVelocity.x * MOVEMENT, jumped ? JUMP : 0, throwerVelocity.z * MOVEMENT);
    return math::add(tiltedUp(thrown), own);
}

Rebound rebound(int dimension, BlockHit const& hit, Vec3 const& before, int bounces) {
    Vec3 position = math::add(hit.hitPos, math::scale(normalOf(hit.face), PUSH));
    Vec3 velocity = math::scale(before, BOUNCE);
    // Not if launched() has already turned it away from there: a hit in its first tick.
    if (math::dot(velocity, normalOf(hit.face)) < 0) velocity = mirrored(velocity, hit.face);
    if ((hit.face == BlockFace::Up && math::length(velocity) < SLOWEST) || bounces >= MAX_BOUNCES) return {position, velocity, true};
    return {position, keepStepClear(dimension, position, velocity), false};
}

std::optional<End> endOf(int dimension, Vec3 const& eye, Vec3 const& view, Trigger const& trigger) {
    using When               = Trigger::When;
    constexpr int LONGEST    = 200; // ticks
    bool const    isFuse     = trigger.when == When::Fuse;
    Vec3          position   = eye, velocity = launched(math::scale(math::normalize(view), SPEED), math::v3(0, 0, 0), false);
    int           bounces    = 0;
    for (int tick = 0; tick <= (isFuse ? trigger.fuse : LONGEST); ++tick) { // the fuse begins a tick after the throw
        if (auto hit = getBlockFromRay(dimension, position, velocity, (float)math::length(velocity))) {
            if (trigger.when == When::Landing && hit->face == BlockFace::Up) return End{hit->hitPos, tick};
            auto next = rebound(dimension, *hit, velocity, ++bounces);
            if (next.rests) return End{next.position, std::max(tick, trigger.fuse)};
            position = next.position;
            velocity = next.velocity;
        }
        position    = math::add(position, velocity);
        velocity.y -= (float)GRAVITY;
    }
    return isFuse ? std::optional{End{position, trigger.fuse}} : std::nullopt;
}

} // namespace xbf::game::GrenadeFlight
