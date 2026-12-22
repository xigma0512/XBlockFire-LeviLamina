#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/components/gun/GunFireComponent.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletAnimation.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/bullet/LagCompensation.h"
#include "xbf/game/combat/weapon/systems/bullet/OffsetCaculator.h"
#include "xbf/game/combat/weapon/systems/gun/GunOffsetSystem.h"
#include "xbf/game/util/Property.h"

#include <optional>

namespace xbf::game::BulletSystem {

namespace {
constexpr double MAX_DISTANCE = 100;

struct Hit {
    Player* target;
    double  distance;
    double  feetHeight; // y of the target's feet at the moment the shooter saw it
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
        if (distance) closest = Hit{player, *distance, box.min.y};
    }
    return closest;
}
} // namespace

Shot prepare(Player& owner, ItemActor const& gunActor) {
    return Shot{
        .eye    = math::add(headLocation(owner), math::v3(0, 0.1, 0)), // the camera
        .offset = getPlayerGunOffset(owner, gunActor),
        .view   = viewDirection(owner),
    };
}

void shoot(Player& owner, std::shared_ptr<ItemActor> const& gunActor, Shot const& shot) {
    int  dimId       = dimensionOf(owner);
    Vec3 eyeLocation = shot.eye;
    Vec3 shootVector = OffsetCalculator::addRandomOffset(shot.view, shot.offset);

    auto hitBlock = getBlockFromRay(dimId, eyeLocation, shootVector, BlockRayOptions{.maxDistance = (float)MAX_DISTANCE});
    // PORT-FIX: the original measured to the corner of the block, up to a block and a half off: players right behind a
    // wall were hit, those right in front of it were not.
    double distance = hitBlock ? math::distance(eyeLocation, hitBlock->hitPos) : MAX_DISTANCE;

    double rewind = LagCompensation::rewindMs(owner);
    if (rewind > 0) rewind += shot.waitedMs; // the others went on moving while the shot waited for its direction
    auto hit = findHit(owner, eyeLocation, shootVector, distance, rewind);
    if (hit) distance = hit->distance;

    // PORT-FIX (latency): effects and damage used to be deferred one tick (Script API system.run); they now happen in
    // the same tick as the raycast.
    Vec3  hitLocation = math::add(eyeLocation, math::scale(shootVector, distance));
    auto* fire        = gunActor->getComponent<GunFireComponent>();
    BulletAnimation::spawnBulletEffects(owner, eyeLocation, shot.view, hitLocation, hitBlock, !fire || !fire->silenced);
    if (hit) DamageSystem::applyBulletDamage(owner, *hit->target, *gunActor, hitLocation, hit->feetHeight);
}

} // namespace xbf::game::BulletSystem
