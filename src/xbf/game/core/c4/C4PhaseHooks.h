#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

#include <functional>
#include <memory>

namespace xbf::game {

// Seam to the bomb-plant phases (gamephase/bombplant/{C4Planted,RoundEnd}.ts), which are ported in a later stage:
// that stage sets these factories on init. Unset => the phase change is skipped (and logged).
struct C4PhaseHooks {
    std::function<std::unique_ptr<IPhaseHandler>()> createC4PlantedPhase; // new C4PlantedPhase()
    std::function<std::unique_ptr<IPhaseHandler>()> createRoundEndPhase;  // new RoundEndPhase()
};
C4PhaseHooks& c4PhaseHooks();

} // namespace xbf::game
