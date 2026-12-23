#pragma once

#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

namespace xbf::game {

class SmokeGrenadeHandler : public GrenadeHandler {
public:
    using GrenadeHandler::GrenadeHandler;
    void execute() override;
};

} // namespace xbf::game
