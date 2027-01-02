#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"
#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game {

struct GrenadeConfig {
    char const* throwSound;
    char const* explodeSound;
    char const* bounceSound;
    GrenadeFlight::Trigger trigger; // thrown overhand
    int                    underhandFuse;
};

class GrenadeHandler {
public:
    GrenadeHandler(ActorId entityId, GrenadeConfig const& config);
    virtual ~GrenadeHandler() = default;

    // Player who threw the grenade (credited with kills); empty: nobody is. Set by GrenadeSystem when the grenade spawns.
    std::optional<PlayerId> ownerId;
    // That of the thrower: it hurts its players only.
    RoomId room = kFirstRoom;

    bool overhand = true;
    int  bounces  = 0;

    [[nodiscard]] GrenadeConfig const& config() const { return mConfig; }

    // Explode sound, then handler + entity removal 3 ticks later. Subclasses call this at the END of their execute().
    virtual void execute();

    // Called once, one tick after spawn (when `overhand` is known, see GrenadeSystem): schedules execute().
    void startFuse();

    // It does not move any more.
    void onRest();

    // It hit a block from above, at `at`. true: it sticks there instead of bouncing.
    virtual bool onLanded(Vec3 const& at) {
        (void)at;
        return false;
    }

protected:
    [[nodiscard]] ActorId entityId() const { return mEntityId; }

private:
    void onFuse();
    void watchForRest();

    ActorId              mEntityId;
    GrenadeConfig const& mConfig;
    bool                 mFuseIsOver = false, mRests = false;
    std::optional<Vec3>  mSeenAt; // by watchForRest()
    int                  mSeenThere = 0;
};

} // namespace xbf::game
