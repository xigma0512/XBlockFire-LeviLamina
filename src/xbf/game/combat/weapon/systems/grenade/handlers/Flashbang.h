#pragma once

#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

namespace xbf::game {

// systems/grenade/handlers/Flashbang.ts
class FlashbangHandler : public GrenadeHandler {
public:
    using GrenadeHandler::GrenadeHandler;
    void execute() override;

private:
    struct BlindLevel {
        double min;
        double max;
        double duration;
        double fadeOut;
    };
    static constexpr BlindLevel kBlindLevels[3] = {
        {0, 50, 1.8, 4.5},
        {50, 75, 1, 3.7},
        {75, 135, 0.75, 2.5},
    };
};

} // namespace xbf::game
