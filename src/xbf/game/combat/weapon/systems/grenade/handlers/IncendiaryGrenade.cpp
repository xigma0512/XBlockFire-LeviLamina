#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

namespace xbf::game {

bool IncendiaryGrenadeHandler::onLanded(Vec3 const& at) {
    if (mHasTriggered) return true;
    mHasTriggered = true;

    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return true;
    }

    AreaEffectSystem::createFireArea(FireAreaOptions{
        .dimension      = dimensionOf(*entity),
        .origin         = at,
        .duration       = 140, // 7 seconds (7 * 20 ticks)
        .radius         = 4,
        .damageInterval = 10, // 0.5 seconds
        .damagePerTick  = 5,
        .sourcePlayer   = ownerId, // credits the thrower in the kill feed
        .weapon         = "incendiary_grenade",
        .room           = room,
    });

    GrenadeHandler::execute();
    return true;
}

} // namespace xbf::game
