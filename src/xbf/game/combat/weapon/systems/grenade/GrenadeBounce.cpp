#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/ui/media/Sound.h"

#include <cmath>

namespace xbf::game::GrenadeBounce {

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

// false: vanilla behaviour, the projectile sticks in the block
bool onProjectileHitBlock(Actor& projectile, BlockHit const& hit, Vec3 const& hitVector) {
    if (!isValid(&projectile)) return false;

    auto handler = GrenadeSystem::getHandler(actorIdOf(projectile));
    if (!handler) return false; // not a grenade
    if (hit.face == BlockFace::Up && handler->onLanded(hit.hitPos)) return false;

    Vec3 position = math::add(hit.hitPos, math::scale(normalOf(hit.face), PUSH));
    teleport(projectile, position);

    // slower with every bounce
    double falloff  = std::pow(handler->bounceFactor(), ++handler->bounces);
    Vec3   velocity = mirrored(math::scale(hitVector, falloff), hit.face);
    if (handler->bounces == 1) {
        Vec3 normal = normalOf(hit.face);
        velocity    = math::sub(velocity, math::scale(normal, math::dot(velocity, normal) * (1 - FIRST_REBOUND)));
    }
    if (math::length(velocity) <= 0.01) return false;

    setVelocity(projectile, keepStepClear(dimensionOf(projectile), position, velocity));
    Sound::playAt(handler->config().bounceSound, dimensionOf(projectile), location(projectile), 2.0f);
    return true;
}
} // namespace

void init() { events::setProjectileHitBlockHandler(onProjectileHitBlock); }

void shutdown() { events::setProjectileHitBlockHandler(nullptr); }

} // namespace xbf::game::GrenadeBounce
