#pragma once

#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

namespace xbf::game {

class IncendiaryGrenadeHandler : public GrenadeHandler {
public:
    using GrenadeHandler::GrenadeHandler;

    // Burns where it lands; it has no fuse.
    bool onLanded(Vec3 const& at) override;

private:
    bool mHasTriggered = false;
};

} // namespace xbf::game
