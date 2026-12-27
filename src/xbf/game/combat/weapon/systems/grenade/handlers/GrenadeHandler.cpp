#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/media/Sound.h"

namespace xbf::game {

GrenadeHandler::GrenadeHandler(ActorId entityId, GrenadeConfig const& config) : mEntityId(entityId), mConfig(config) {}

void GrenadeHandler::execute() {
    if (auto* entity = findActor(mEntityId)) {
        Sound::playAt(mConfig.explodeSound, dimensionOf(*entity), location(*entity), 5.0f);
        setVelocity(*entity, math::v3(0, 0, 0)); // it is seen for some ticks more, but no longer flies
    }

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
    if (mConfig.trigger.when == GrenadeFlight::Trigger::When::Landing) return;

    // Handlers of removed entities are dropped by GrenadeSystem, so a stale fuse does nothing. -1: this runs one tick after
    // the spawn.
    scheduler().runTimeout(
        [id = mEntityId] {
            if (auto handler = GrenadeSystem::getHandler(id)) handler->onFuse();
        },
        (overhand ? mConfig.trigger.fuse : mConfig.underhandFuse) - 1
    );
}

void GrenadeHandler::onFuse() {
    mFuseIsOver = true;
    if (mConfig.trigger.when == GrenadeFlight::Trigger::When::Fuse || mRests) execute();
    else watchForRest();
}

// One that hits a dropped gun stays there, without a word about it.
void GrenadeHandler::watchForRest() {
    auto* entity = findActor(mEntityId);
    if (mRests || !entity) return;
    constexpr int EVERY = 5; // ticks
    Vec3          at    = location(*entity);
    if (mSeenAt && math::distance(at, *mSeenAt) < 0.01) return onRest();
    mSeenAt = at;
    scheduler().runTimeout(
        [id = mEntityId] {
            if (auto handler = GrenadeSystem::getHandler(id)) handler->watchForRest();
        },
        EVERY
    );
}

void GrenadeHandler::onRest() {
    if (mRests) return;
    mRests = true;
    if (mConfig.trigger.when == GrenadeFlight::Trigger::When::Rest && mFuseIsOver) execute();
}

} // namespace xbf::game
