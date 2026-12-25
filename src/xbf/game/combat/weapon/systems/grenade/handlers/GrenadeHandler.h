#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game {

struct GrenadeConfig {
    char const* throwSound;
    char const* explodeSound;
    char const* bounceSound;
    int         overhandFuse; // ticks from the throw to execute(); 0: no fuse
    int         underhandFuse;
};

class GrenadeHandler {
public:
    GrenadeHandler(ActorId entityId, GrenadeConfig const& config);
    virtual ~GrenadeHandler() = default;

    // Player who threw the grenade (credited with kills); empty: nobody is. Set by GrenadeSystem when the grenade spawns.
    std::optional<PlayerId> ownerId;

    bool overhand = true;
    int  bounces  = 0;

    [[nodiscard]] double             bounceFactor() const { return overhand ? GrenadeFlight::OVERHAND_BOUNCE : GrenadeFlight::UNDERHAND_BOUNCE; }
    [[nodiscard]] GrenadeConfig const& config() const { return mConfig; }

    // Explode sound, then handler + entity removal 3 ticks later. Subclasses call this at the END of their execute().
    virtual void execute();

    // Called once, one tick after spawn (when `overhand` is known, see GrenadeSystem): schedules execute().
    void startFuse();

    // It hit a block from above, at `at`. true: it sticks there instead of bouncing.
    virtual bool onLanded(Vec3 const& at) {
        (void)at;
        return false;
    }

protected:
    [[nodiscard]] ActorId entityId() const { return mEntityId; }

private:
    ActorId              mEntityId;
    GrenadeConfig const& mConfig;
};

} // namespace xbf::game
