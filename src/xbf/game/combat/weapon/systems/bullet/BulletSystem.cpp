#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletAnimation.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/bullet/LagCompensation.h"
#include "xbf/game/util/Property.h"

#include <optional>

namespace xbf::game::BulletSystem {

namespace {
constexpr double MAX_DISTANCE = 100;

struct Hit {
    Player* target;
    double  distance;
    AABB    box; // the target's hitbox at the moment the shooter saw it
};

// The closest living player on the ray, teammates too: they stop bullets.
// `rewind`: how old the picture was that the shooter aimed at.
std::optional<Hit> findHit(Player& shooter, Vec3 const& eye, Vec3 const& direction, double maxDistance, double rewind) {
    int                dim    = dimensionOf(shooter);
    std::optional<Hit> closest;
    for (auto* player : allPlayers()) {
        if (player == &shooter || dimensionOf(*player) != dim || !isValid(player)) continue;
        if (!prop::isAlive(*player).value_or(false) || InvincibilitySystem::isInvincible(*player)) continue;
        AABB box      = LagCompensation::boxAt(*player, rewind);
        auto distance = rayBox(eye, direction, box, closest ? closest->distance : maxDistance);
        if (distance) closest = Hit{player, *distance, box};
    }
    return closest;
}

double spreadOf(Player& player, GunActor const& gun) {
    auto const& offset = gun.config.offset;
    if (isSneaking(player)) return offset.scope;
    return prop::nativeBool(player, prop::kIsMoving).value_or(false) ? offset.hipfire + offset.movement : offset.hipfire;
}

// Turned about the world X, Y and Z axes in that order, by up to `spread` (radians) each.
Vec3 scattered(Vec3 direction, double spread) {
    double x = (math::random() * 2 - 1) * spread, y = (math::random() * 2 - 1) * spread, z = (math::random() * 2 - 1) * spread;
    return math::normalize(math::rotateZ(math::rotateY(math::rotateX(direction, x), y), z));
}
} // namespace

Shot prepare(Player& owner, GunActor const& gunActor) {
    return Shot{
        .feet   = location(owner),
        .eye    = math::add(headLocation(owner), math::v3(0, 0.1, 0)), // the camera
        .offset = spreadOf(owner, gunActor),
    };
}

void shoot(Player& owner, GunActor const& gunActor, Shot const& shot) {
    int  dimId       = dimensionOf(owner);
    Vec3 eyeLocation = shot.eye;
    Vec3 shootVector = scattered(shot.view, shot.offset);

    auto hitBlock = getBlockFromRay(dimId, eyeLocation, shootVector, (float)MAX_DISTANCE);
    // To the hit point, not to the corner of the block: that would hit players right behind a wall.
    double distance = hitBlock ? math::distance(eyeLocation, hitBlock->hitPos) : MAX_DISTANCE;

    double rewind = LagCompensation::rewindMs(owner);
    if (rewind > 0) rewind += shot.waitedMs; // the others went on moving while the shot waited for its direction
    auto hit = findHit(owner, eyeLocation, shootVector, distance, rewind);
    if (hit) {
        distance = hit->distance;
        hitBlock.reset(); // the bullet stops here: no hole in the wall behind
    }

    Vec3 hitLocation = math::add(eyeLocation, math::scale(shootVector, distance));
    BulletAnimation::spawnBulletEffects(owner, eyeLocation, shot.view, hitLocation, hitBlock, !gunActor.config.fire.silenced);
    if (hit) DamageSystem::applyBulletDamage(owner, *hit->target, gunActor, shot.feet, hitLocation, hit->box);
}

} // namespace xbf::game::BulletSystem
