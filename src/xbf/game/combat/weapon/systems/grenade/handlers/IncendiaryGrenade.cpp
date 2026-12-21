#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

namespace xbf::game {

void IncendiaryGrenadeHandler::trigger() {
    if (mHasTriggered) return;
    mHasTriggered = true;

    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return;
    }

    AreaEffectSystem::createFireArea(FireAreaOptions{
        .dimension      = dimensionOf(*entity),
        .origin         = location(*entity),
        .duration       = 140, // 7 seconds (7 * 20 ticks)
        .radius         = 3,
        .damageInterval = 10, // 0.5 seconds
        .damagePerTick  = 5,
        .sourcePlayer   = ownerId, // PORT-FIX: credit the thrower (the original passed no source: no kill feed)
        .weapon         = "incendiary_grenade",
    });

    GrenadeHandler::execute();
}

} // namespace xbf::game
