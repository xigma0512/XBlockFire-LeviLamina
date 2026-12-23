#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/ui/media/Sound.h"

namespace xbf::game {

GrenadeHandler::GrenadeHandler(ActorId entityId, GrenadeConfig const& config) : mEntityId(entityId), mConfig(config) {
    if (auto* entity = findActor(entityId)) Sound::playAt(config.throwSound, dimensionOf(*entity), location(*entity), 3.0f);
}

void GrenadeHandler::execute() {
    if (auto* entity = findActor(mEntityId)) Sound::playAt(mConfig.explodeSound, dimensionOf(*entity), location(*entity), 5.0f);

    scheduler().runTimeout(
        [id = mEntityId] {
            GrenadeSystem::removeHandler(id);
            // The entity may already be gone (BP timer despawn); remove only when still valid.
            if (auto* actor = findActor(id); actor && isValid(actor)) removeEntity(*actor);
        },
        3
    );
}

void GrenadeHandler::startFuse() {
    int fuse = overhand ? mConfig.overhandFuse : mConfig.underhandFuse;
    if (fuse <= 0) return;

    // Handlers of removed entities are dropped by GrenadeSystem, so a stale fuse does nothing. -1: this runs one tick after
    // the spawn.
    scheduler().runTimeout(
        [id = mEntityId] {
            if (auto handler = GrenadeSystem::getHandler(id)) handler->execute();
        },
        fuse - 1
    );
}

} // namespace xbf::game
