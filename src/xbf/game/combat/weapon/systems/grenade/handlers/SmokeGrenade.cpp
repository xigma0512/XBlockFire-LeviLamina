#include "xbf/game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

#include <memory>

namespace xbf::game {

void SmokeGrenadeHandler::execute() {
    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return;
    }
    int  dimension = dimensionOf(*entity);
    Vec3 loc       = location(*entity);

    // Interval default = every tick; emitter outlives the entity (300 ticks).
    auto generatingSmoke = std::make_shared<TaskId>(scheduler().runInterval(
        [dimension, loc] {
            for (int i = 0; i < 2; ++i) spawnParticle(dimension, "minecraft:huge_explosion_emitter", loc);
        },
        1
    ));

    constexpr int duration = 300;
    scheduler().runTimeout([generatingSmoke] { scheduler().clearRun(*generatingSmoke); }, duration);

    GrenadeHandler::execute();
}

} // namespace xbf::game
