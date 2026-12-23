#include "xbf/game/combat/explosion/ExplosionSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/combat/explosion/ExplosionDamage.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game::ExplosionSystem {

void explode(ExplosionSystemOptions const& options) {
    for (int i = 0; i < options.particleCount; ++i)
        spawnParticle(options.dimension, "minecraft:huge_explosion_emitter", options.location);

    for (auto* player : MemberManager::getPlayers({.is_alive = true})) {
        double damage = calculateExplosionDamage({
            .distance  = math::distance(options.location, location(*player)),
            .radius    = options.radius,
            .minDamage = options.minDamage,
            .maxDamage = options.maxDamage,
        });
        if (damage <= 0) continue;
        if (options.obstacleBlocked && isLineBlocked(options.dimension, options.location, headLocation(*player))) continue;

        applyAreaDamage(*player, damage, options.sourcePlayer, options.weapon);
    }
}

} // namespace xbf::game::ExplosionSystem
