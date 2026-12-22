#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

#include <functional>
#include <memory>

namespace xbf::game {

// Filled by BombPlantMode, so that the C4 states do not depend on the bomb-plant phases. Unset => the phase change is skipped (and logged).
struct C4PhaseHooks {
    std::function<std::unique_ptr<IPhaseHandler>()> createC4PlantedPhase; // new C4PlantedPhase()
    std::function<std::unique_ptr<IPhaseHandler>()> createRoundEndPhase;  // new RoundEndPhase()
};
C4PhaseHooks& c4PhaseHooks();

} // namespace xbf::game
