#include "xbf/game/combat/explosion/ExplosionSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/combat/explosion/ExplosionDamage.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/RoomAudience.h"

namespace xbf::game::ExplosionSystem {

bool isShielded(int dimension, Vec3 const& eye, Vec3 const& at) {
    if (!isLineBlocked(dimension, eye, at)) return false;
    constexpr double ABOVE = 0.25, CLEARANCE = 0.15; // no less, or it could look through a low ceiling
    // Downwards: a ray that starts on the face the grenade lies on (a stair, a slab) would hit that face.
    if (isLineBlocked(dimension, math::add(at, math::v3(0, ABOVE + CLEARANCE, 0)), at)) return true;
    return isLineBlocked(dimension, eye, math::add(at, math::v3(0, ABOVE, 0)));
}

void explode(ExplosionSystemOptions const& options) {
    for (int i = 0; i < options.particleCount; ++i)
        RoomAudience::particle(options.room, options.dimension, "minecraft:huge_explosion_emitter", options.location);

    for (auto* player : MemberManager::getPlayers(options.room, {.is_alive = true})) {
        double damage = calculateExplosionDamage({
            .distance  = math::distance(options.location, location(*player)),
            .radius    = options.radius,
            .minDamage = options.minDamage,
            .maxDamage = options.maxDamage,
        });
        if (damage <= 0) continue;
        if (options.obstacleBlocked && isShielded(options.dimension, headLocation(*player), options.location)) continue;

        applyAreaDamage(*player, damage, options.sourcePlayer, options.weapon);
    }
}

} // namespace xbf::game::ExplosionSystem
