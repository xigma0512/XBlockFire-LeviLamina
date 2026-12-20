#include "xbf/game/core/phase/BlankPhaseHandler.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"

namespace xbf::game {

void BlankPhase::on_running() {
    // PhaseManager::updatePhase ignores a null phase (no mode registered yet) so this never crashes.
    PhaseManager::updatePhase(gameroom().activeMode().createIdlePhase());
}

} // namespace xbf::game
