#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/RoomAudience.h"

namespace xbf::game {

GrenadeHandler::GrenadeHandler(ActorId entityId, GrenadeConfig const& config) : mEntityId(entityId), mConfig(config) {}

void GrenadeHandler::execute() {
    if (auto* entity = findActor(mEntityId)) {
        RoomAudience::sound(room, dimensionOf(*entity), mConfig.explodeSound, location(*entity), 5.0f);
        setVelocity(*entity, math::v3(0, 0, 0)); // it is seen for some ticks more, but no longer flies
        prop::setNative(*entity, prop::kGrenadeSpin, 0);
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
    watchForRest();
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
}

// One that hits a dropped gun stays there, without a word about it.
void GrenadeHandler::watchForRest() {
    auto* entity = findActor(mEntityId);
    if (mRests || !entity) return;
    constexpr int EVERY = 3; // ticks
    Vec3          at    = location(*entity);
    mSeenThere          = mSeenAt && math::distance(at, *mSeenAt) < 0.01 ? mSeenThere + 1 : 0;
    if (mSeenThere == 2) return onRest(); // once: also one thrown straight up, around its highest point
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
    if (auto* entity = findActor(mEntityId)) {
        prop::setNative(*entity, prop::kGrenadeSpin, 0);
        // on a dropped gun or C4, which onLanded() is not called for
        if (mConfig.trigger.when == GrenadeFlight::Trigger::When::Landing) onLanded(location(*entity));
    }
    if (mConfig.trigger.when == GrenadeFlight::Trigger::When::Rest && mFuseIsOver) execute();
}

} // namespace xbf::game
