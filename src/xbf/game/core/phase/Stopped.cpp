#include "xbf/game/core/phase/Stopped.h"

#include "xbf/api/Output.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"

namespace xbf::game {

void StoppedPhase::on_running() { PhaseManager::updatePhase(gameroom().activeMode().createIdlePhase()); }

void StoppedPhase::on_exit() {
    LateShop::closeAll(); // opened by the end of the buying phase
    resetC4ToIdle();
    UiStateManager::clearState();
    for (auto* player : MemberManager::getPlayers()) xbf::closeAllForms(*player);
    PhaseHelpers::returnPlayersToLobby();
}

} // namespace xbf::game
