#pragma once

#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

namespace xbf::game {

// systems/grenade/handlers/IncendiaryGrenade.ts
class IncendiaryGrenadeHandler : public GrenadeHandler {
public:
    using GrenadeHandler::GrenadeHandler;

    // No fuse: only triggered by GrenadeBounce on an Up-face hit.
    void startFuse() override {}
    void trigger();

private:
    bool mHasTriggered = false;
};

} // namespace xbf::game
