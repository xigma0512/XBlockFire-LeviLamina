#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/components/gun/GunFireComponent.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletAnimation.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/bullet/OffsetCaculator.h"
#include "xbf/game/combat/weapon/systems/gun/GunOffsetSystem.h"
#include "xbf/game/util/Property.h"

#include <optional>

namespace xbf::game::BulletSystem {

namespace {
constexpr double MAX_DISTANCE = 100;

struct HitEntity {
    ActorId                  id;
    bool                     isPlayer;
    double                   distance;
};

std::optional<HitEntity> getHitEntityRaycast(
    int dimId, Vec3 const& origin, Vec3 const& shootVector, std::string const& shooterName, double distance
) {
    if (distance == -1) distance = MAX_DISTANCE;
    auto hits = getEntitiesFromRay(
        dimId, origin, shootVector, EntityRayOptions{.maxDistance = (float)distance, .excludeNames = {shooterName}}
    );

    for (auto const& hit : hits) {
        if (!hit.actor) continue;
        // entity_dynamic_property(entity, 'player:is_alive') truthy: removes every non-player entity.
        if (!getDynamicBool(actorIdOf(*hit.actor), prop::kIsAlive, false)) continue;
        if (auto* player = asPlayer(hit.actor)) {
            if (InvincibilitySystem::isInvincible(*player)) continue;
        }
        return HitEntity{actorIdOf(*hit.actor), isPlayer(*hit.actor), hit.distance};
    }
    return std::nullopt;
}
} // namespace

void shoot(Player& owner, std::shared_ptr<ItemActor> const& gunActor) {
    int  dimId       = dimensionOf(owner);
    Vec3 eyeLocation = math::add(headLocation(owner), math::v3(0, 0.1, 0)); // the camera

    Vec3   viewVector   = viewDirection(owner);
    double playerOffset = getPlayerGunOffset(owner, *gunActor);
    Vec3   shootVector  = OffsetCalculator::addRandomOffset(viewVector, playerOffset);

    // getHitBlockRaycast
    auto hitBlock = getBlockFromRay(dimId, eyeLocation, shootVector, BlockRayOptions{.maxDistance = (float)MAX_DISTANCE});
    // getHitBlockDistance: distance to the block's integer origin corner (original imprecision kept).
    double hitBlockDistance = MAX_DISTANCE;
    if (hitBlock) {
        hitBlockDistance = math::distance(eyeLocation, math::v3(hitBlock->block.x, hitBlock->block.y, hitBlock->block.z));
    }

    auto hitEntity = getHitEntityRaycast(dimId, eyeLocation, shootVector, nameOf(owner), hitBlockDistance);

    // PORT-FIX (latency): effects and damage used to be deferred one tick (Script API system.run); they now happen in
    // the same tick as the raycast.
    double finalDistance = hitBlockDistance;
    if (hitEntity && hitEntity->distance < hitBlockDistance) finalDistance = hitEntity->distance;

    // Exact physical hit location: Start + (Direction * Distance)
    Vec3 exactHitLocation = math::add(eyeLocation, math::scale(shootVector, finalDistance));

    auto* fire = gunActor->getComponent<GunFireComponent>();
    BulletAnimation::spawnBulletEffects(owner, exactHitLocation, hitBlock, !fire || !fire->silenced);

    if (hitEntity && hitEntity->isPlayer) {
        auto* target = findPlayer(hitEntity->id);
        if (target && isValid(target)) {
            Vec3 hitLocation = math::add(eyeLocation, math::scale(shootVector, hitEntity->distance));
            DamageSystem::applyBulletDamage(owner, *target, *gunActor, hitLocation);
        }
    }
}

} // namespace xbf::game::BulletSystem
