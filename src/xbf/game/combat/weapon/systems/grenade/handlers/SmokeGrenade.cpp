#include "xbf/game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

namespace xbf::game {

namespace {
constexpr int DURATION = 18 * 20; // ticks
}

void SmokeGrenadeHandler::execute() {
    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return;
    }
    AreaEffectSystem::createSmoke(dimensionOf(*entity), location(*entity), DURATION, room);
    GrenadeHandler::execute();
}

} // namespace xbf::game
