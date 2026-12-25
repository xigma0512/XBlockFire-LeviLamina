#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"

#include "xbf/api/Math.h"

#include <cmath>
#include <numbers>

namespace xbf::game::GrenadeFlight {

namespace {
constexpr double PUSH          = 0.1; // off the face that was hit
constexpr double FIRST_REBOUND = 0.7; // the first bounce comes off the face weaker by this; the speed along it stays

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
} // namespace

Vec3 tiltedUp(Vec3 const& v, bool jumped) {
    constexpr double TILT = 5.0, JUMP_TILT = 15.0; // degrees, for a level throw
    double           tilt  = jumped ? JUMP_TILT : TILT;
    double           level = std::hypot(v.x, v.z), speed = math::length(v);
    if (level < 1e-3) return v;
    constexpr double RIGHT_ANGLE = std::numbers::pi / 2;
    double           pitch       = std::atan2(v.y, level);
    pitch += tilt / 90.0 * (RIGHT_ANGLE - std::abs(pitch));
    double flat = speed * std::cos(pitch) / level;
    return math::v3(v.x * flat, speed * std::sin(pitch), v.z * flat);
}

Rebound rebound(int dimension, BlockHit const& hit, Vec3 const& before, int bounces, double bounceFactor) {
    Vec3 normal   = normalOf(hit.face);
    Vec3 position = math::add(hit.hitPos, math::scale(normal, PUSH));
    Vec3 velocity = mirrored(math::scale(before, std::pow(bounceFactor, bounces)), hit.face); // slower with every bounce
    if (bounces == 1) velocity = math::sub(velocity, math::scale(normal, math::dot(velocity, normal) * (1 - FIRST_REBOUND)));
    if (math::length(velocity) <= 0.01) return {position, velocity, true};
    return {position, keepStepClear(dimension, position, velocity), false};
}

std::optional<Vec3> endOf(int dimension, Vec3 const& eye, Vec3 const& view, int fuse) {
    constexpr int MAX_TICKS = 60;
    Vec3          position = eye, velocity = tiltedUp(math::scale(math::normalize(view), SPEED), false);
    int           bounces  = 0;
    for (int tick = 0; tick <= (fuse > 0 ? fuse : MAX_TICKS); ++tick) { // the fuse begins a tick after the throw
        if (auto hit = getBlockFromRay(dimension, position, velocity, (float)math::length(velocity))) {
            if (fuse == 0 && hit->face == BlockFace::Up) return hit->hitPos;
            auto next = rebound(dimension, *hit, velocity, ++bounces, OVERHAND_BOUNCE);
            if (next.stays) return next.position;
            position = next.position;
            velocity = next.velocity;
        }
        position    = math::add(position, velocity);
        velocity.y -= (float)GRAVITY;
    }
    return fuse > 0 ? std::optional{position} : std::nullopt;
}

} // namespace xbf::game::GrenadeFlight
