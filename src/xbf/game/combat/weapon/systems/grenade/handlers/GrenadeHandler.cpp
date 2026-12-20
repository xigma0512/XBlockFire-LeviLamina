#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/components/GrenadeComponent.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/ui/media/Sound.h"

namespace xbf::game {

GrenadeHandler::GrenadeHandler(std::shared_ptr<GrenadeEntityActor> actor) : entityActor(std::move(actor)) { spawn(); }

void GrenadeHandler::spawn() {
    if (auto* grenadeComp = entityActor->getComponent<GrenadeComponent>()) {
        auto* entity = findActor(entityId());
        if (entity && grenadeComp->throwing_sound) {
            Sound::playAt(*grenadeComp->throwing_sound, dimensionOf(*entity), location(*entity), 3.0f);
        }
    }
}

void GrenadeHandler::execute() {
    if (auto* grenadeComp = entityActor->getComponent<GrenadeComponent>()) {
        auto* entity = findActor(entityId());
        if (entity && grenadeComp->explode_sound) {
            Sound::playAt(*grenadeComp->explode_sound, dimensionOf(*entity), location(*entity), 5.0f);
        }

        ActorId id = entityId();
        scheduler().runTimeout(
            [id] {
                GrenadeSystem::removeHandler(id);
                // PORT-FIX: the entity may already be gone (BP timer despawn); remove only when still valid.
                if (auto* actor = findActor(id); actor && isValid(actor)) removeEntity(*actor);
            },
            3
        );
    }
}

void GrenadeHandler::startFuse() {
    auto* grenadeComp = entityActor->getComponent<GrenadeComponent>();
    if (!grenadeComp) return;

    // executeDelay counts from the spawn tick; this runs one tick after spawn.
    int        delay = std::max(0, grenadeComp->executeDelay - 1);
    ActorId    id    = entityId();
    scheduler().runTimeout(
        [id] {
            // PORT-FIX: handlers of removed entities are dropped by GrenadeSystem, so a stale fuse is a no-op.
            if (auto handler = GrenadeSystem::getHandler(id)) handler->execute();
        },
        delay
    );
}

} // namespace xbf::game
