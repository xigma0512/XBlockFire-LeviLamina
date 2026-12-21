#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/game/combat/weapon/components/GrenadeComponent.h"
#include "xbf/game/combat/weapon/components/ProjectileReboundComponent.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"
#include "xbf/game/ui/media/Sound.h"

#include <cmath>
#include <unordered_map>

namespace xbf::game {

namespace {
constexpr double offsetValue = 0.1;

Vec3 mirrorOf(GrenadeBounceFace face) {
    switch (face) {
    case GrenadeBounceFace::Down:
    case GrenadeBounceFace::Up: return math::v3(1, -1, 1);
    case GrenadeBounceFace::West:
    case GrenadeBounceFace::East: return math::v3(-1, 1, 1);
    default: return math::v3(1, 1, -1); // North / South
    }
}

GrenadeBounceFace faceOf(BlockFace face) {
    switch (face) {
    case BlockFace::Down: return GrenadeBounceFace::Down;
    case BlockFace::Up: return GrenadeBounceFace::Up;
    case BlockFace::North: return GrenadeBounceFace::North;
    case BlockFace::South: return GrenadeBounceFace::South;
    case BlockFace::West: return GrenadeBounceFace::West;
    default: return GrenadeBounceFace::East;
    }
}

std::unordered_map<ActorId, int> bounces;

// The engine still moves the projectile by its new velocity in the tick of the hit, without another collision check: in
// a corner that step would carry it through the next block. Mirrors the velocity at every block in the way as well.
Vec3 keepStepClear(int dimension, Vec3 const& from, Vec3 velocity) {
    constexpr double MARGIN = 0.05; // stay a little off the surface
    for (int i = 0; i < 3; ++i) {
        double step = math::length(velocity);
        if (step <= 0) return velocity;
        auto hit = getBlockFromRay(dimension, from, velocity, BlockRayOptions{.maxDistance = (float)(step + MARGIN)});
        if (!hit) return velocity;
        Vec3 mirror = mirrorOf(faceOf(hit->face));
        velocity    = math::v3(velocity.x * mirror.x, velocity.y * mirror.y, velocity.z * mirror.z);
    }
    return math::v3(0, 0, 0); // no way out in this tick: let it drop from here
}

bool onProjectileHitBlock(Actor& projectile, BlockHit const& hit, Vec3 const& hitVector) {
    if (!isValid(&projectile)) return false;

    ActorId id      = actorIdOf(projectile);
    auto    handler = GrenadeSystem::getHandler(id);
    if (!handler) return false; // not a grenade (or no handler): vanilla stick_in_ground

    if (!bounces.contains(id)) bounces[id] = 1;

    int  count = bounces[id];
    auto face  = faceOf(hit.face);

    if (auto* incendiary = dynamic_cast<IncendiaryGrenadeHandler*>(handler.get())) {
        if (face == GrenadeBounceFace::Up) {
            incendiary->trigger();
            return false; // original: no teleport / bounce; the grenade sticks
        }
    }

    // block origin + faceLocation (the true hit point, already on the surface) + a small push off the face.
    // PORT-FIX: positive faces no longer add a whole block (see BulletAnimation::spawnBulletHole).
    Vec3 blockOrigin = math::v3(hit.block.x, hit.block.y, hit.block.z);
    Vec3 position    = math::add(math::add(blockOrigin, hit.faceLocation), getGrenadeTeleportOffset(face));
    teleport(projectile, position);

    bounces[id] = count + 1;

    auto* reboundComp = handler->entityActor->getComponent<ProjectileReboundComponent>();
    if (!reboundComp) return false;
    Vec3 reboundVector = calculateGrenadeReboundVector(hitVector, face, reboundComp->bounceFactor, count);
    if (math::length(reboundVector) <= 0.01) return false;

    setVelocity(projectile, keepStepClear(dimensionOf(projectile), position, reboundVector));
    if (auto* grenadeComp = handler->entityActor->getComponent<GrenadeComponent>()) {
        if (grenadeComp->bounce_sound) {
            Sound::playAt(*grenadeComp->bounce_sound, dimensionOf(projectile), location(projectile), 2.0f);
        }
    }
    return true;
}
} // namespace

Vec3 getGrenadeTeleportOffset(GrenadeBounceFace face) {
    switch (face) {
    case GrenadeBounceFace::Up: return math::v3(0, offsetValue, 0);
    case GrenadeBounceFace::Down: return math::v3(0, -offsetValue, 0);
    case GrenadeBounceFace::South: return math::v3(0, 0, offsetValue);
    case GrenadeBounceFace::North: return math::v3(0, 0, -offsetValue);
    case GrenadeBounceFace::East: return math::v3(offsetValue, 0, 0);
    default: return math::v3(-offsetValue, 0, 0); // West
    }
}

Vec3 calculateGrenadeReboundVector(Vec3 const& hitVector, GrenadeBounceFace face, double bounceFactor, int bounceCount) {
    double falloff = std::pow(bounceFactor, bounceCount);
    Vec3   mirror  = mirrorOf(face);

    return math::v3(hitVector.x * falloff * mirror.x, hitVector.y * falloff * mirror.y, hitVector.z * falloff * mirror.z);
}

namespace GrenadeBounce {

void init() { events::setProjectileHitBlockHandler(onProjectileHitBlock); }

void shutdown() {
    events::setProjectileHitBlockHandler(nullptr);
    bounces.clear();
}

void forget(ActorId entityId) { bounces.erase(entityId); }

} // namespace GrenadeBounce

} // namespace xbf::game
