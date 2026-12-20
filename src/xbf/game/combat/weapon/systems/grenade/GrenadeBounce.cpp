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

    // Original formula kept verbatim: block origin + faceLocation (already on the surface) + offset, where the
    // positive faces add 1 + offsetValue (so the grenade is placed up to a block off the surface).
    Vec3 blockOrigin = math::v3(hit.block.x, hit.block.y, hit.block.z);
    teleport(projectile, math::add(math::add(blockOrigin, hit.faceLocation), getGrenadeTeleportOffset(face)));

    bounces[id] = count + 1;

    auto* reboundComp = handler->entityActor->getComponent<ProjectileReboundComponent>();
    if (!reboundComp) return false;
    Vec3 reboundVector = calculateGrenadeReboundVector(hitVector, face, reboundComp->bounceFactor, count);
    if (math::length(reboundVector) <= 0.01) return false;

    setVelocity(projectile, reboundVector);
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
    case GrenadeBounceFace::Up: return math::v3(0, 1 + offsetValue, 0);
    case GrenadeBounceFace::Down: return math::v3(0, -offsetValue, 0);
    case GrenadeBounceFace::South: return math::v3(0, 0, 1 + offsetValue);
    case GrenadeBounceFace::North: return math::v3(0, 0, -offsetValue);
    case GrenadeBounceFace::East: return math::v3(1 + offsetValue, 0, 0);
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
