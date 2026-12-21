#include "xbf/game/combat/explosion/ExplosionSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/combat/explosion/ExplosionDamage.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/media/Sound.h"

namespace xbf::game::ExplosionSystem {

namespace {
bool hasObstacle(ExplosionSystemOptions const& options, Player& player) {
    Vec3   targetLocation = headLocation(player);
    Vec3   connectVector  = math::sub(targetLocation, options.location);
    double distance       = math::length(connectVector);
    if (distance <= 0) return false;

    auto raycast = getBlockFromRay(
        options.dimension,
        options.location,
        math::normalize(connectVector),
        BlockRayOptions{.maxDistance = (float)distance, .includeLiquidBlocks = false}
    );
    return raycast.has_value();
}
} // namespace

void explode(ExplosionSystemOptions const& options) {
    std::string particleType  = options.particleType.value_or("minecraft:huge_explosion_emitter");
    int         particleCount = options.particleCount.value_or(1);

    if (options.soundId) Sound::playAt(*options.soundId, options.dimension, options.location);

    for (int i = 0; i < particleCount; ++i) spawnParticle(options.dimension, particleType, options.location);

    // Collect ids first: applyAreaDamage emits playerDied whose handlers may mutate the player list.
    std::vector<PlayerId> ids;
    for (auto* player : MemberManager::getPlayers({.is_alive = true})) ids.push_back(idOf(*player));

    for (PlayerId id : ids) {
        auto* player = findPlayer(id);
        if (!player) continue;
        if (options.obstacleBlocked && hasObstacle(options, *player)) continue;

        double distance = math::distance(options.location, location(*player));
        double damage   = calculateExplosionDamage({
            .distance  = distance,
            .radius    = options.radius,
            .minDamage = options.minDamage,
            .maxDamage = options.maxDamage,
        });
        if (damage <= 0) continue;

        applyAreaDamage(*player, damage, options.sourcePlayer, options.weapon);
    }
}

} // namespace xbf::game::ExplosionSystem
