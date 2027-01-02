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
#include "xbf/game/player/MemberManager.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace xbf::game::BulletSystem {

namespace {
constexpr double MAX_DISTANCE = 100;
constexpr double DEGREE       = std::numbers::pi / 180;
// The SprayFan: 90 degrees wide, and the bullets stay out of the half next to the crosshair, so that every shot of a spray is
// further off than the ones before and pulling down helps.
constexpr double FAN_HALF_ANGLE = 45;
constexpr double FAN_NEAR       = 0.5;

struct Hit {
    Player* target;
    double  distance;
    AABB    box; // the target's hitbox at the moment the shooter saw it
};

// The closest living player on the ray. Bullets go past teammates.
// `rewind`: how old the picture was that the shooter aimed at.
std::optional<Hit> findHit(Player& shooter, Vec3 const& eye, Vec3 const& direction, double maxDistance, double rewind) {
    int                dim    = dimensionOf(shooter);
    std::optional<Hit> closest;
    for (auto* player : allPlayers()) {
        if (player == &shooter || dimensionOf(*player) != dim || !isValid(player)) continue;
        if (!MemberManager::sameRoom(shooter, *player) || DamageSystem::isTeamDamage(shooter, *player)) continue;
        if (!prop::isAlive(*player).value_or(false) || InvincibilitySystem::isInvincible(*player)) continue;
        AABB box      = LagCompensation::boxAt(*player, rewind);
        auto distance = rayBox(eye, direction, box, closest ? closest->distance : maxDistance);
        if (distance) closest = Hit{player, *distance, box};
    }
    return closest;
}

// Somewhere in the fan that opens upwards from the crosshair. `most`: degrees to its edge.
Vec3 fanned(Vec3 const& direction, double most) {
    if (most <= 0) return direction;
    double away  = most * DEGREE * (FAN_NEAR + (1 - FAN_NEAR) * math::random());
    double aside = FAN_HALF_ANGLE * DEGREE * (math::random() * 2 - 1); // 0: straight up
    Vec3   right = math::cross(direction, Vec3{0, 1, 0});
    if (math::length(right) < 1e-4) right = Vec3{1, 0, 0}; // looking straight up or down
    right     = math::normalize(right);
    Vec3 up   = math::cross(right, direction);
    Vec3 edge = math::add(math::scale(up, std::cos(aside)), math::scale(right, std::sin(aside)));
    return math::normalize(math::add(math::scale(direction, std::cos(away)), math::scale(edge, std::sin(away))));
}

// Turned about the world X, Y and Z axes in that order, by up to `spread` (radians) each.
Vec3 scattered(Vec3 direction, double spread) {
    double x = (math::random() * 2 - 1) * spread, y = (math::random() * 2 - 1) * spread, z = (math::random() * 2 - 1) * spread;
    return math::normalize(math::rotateZ(math::rotateY(math::rotateX(direction, x), y), z));
}
} // namespace

Shot prepare(Player& owner, double spread, double fan) {
    return Shot{
        .feet   = location(owner),
        .eye    = math::add(headLocation(owner), math::v3(0, 0.1, 0)), // the camera
        .offset = spread,
        .fan    = fan,
    };
}

double middleOfFan(double fan) {
    double half = FAN_HALF_ANGLE * DEGREE;
    return fan * (1 + FAN_NEAR) / 2 * std::sin(half) / half;
}

void shoot(Player& owner, GunActor const& gunActor, Shot const& shot) {
    int  dimId       = dimensionOf(owner);
    Vec3 eyeLocation = shot.eye;
    Vec3 shootVector = scattered(fanned(shot.view, shot.fan), shot.offset);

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
