#include "xbf/game/core/phase/Stopped.h"

#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void StoppedPhase::on_running() {
    auto& mode = room().activeMode();
    room().phases().updatePhase(mRestart ? mode.createForceStartPhase() : mode.createIdlePhase());
}

void StoppedPhase::on_exit() {
    PlayerDeathHandler::finishRound(room().id());
    LateShop::closeAll(room().id()); // opened by the end of the buying phase
    room().c4().reset();
    gameEvents::matchStopped().emit(room().id());
    for (auto* player : room().players()) xbf::closeAllForms(*player);
    if (!mRestart) {
        PhaseHelpers::returnPlayersToLobby(room());
        return;
    }

    PhaseHelpers::clearBattlefield(room());
    for (auto* player : room().players()) PhaseHelpers::disarm(*player);
    ActorManager::clear(room().id()); // nobody holds a gun of the old match any more
    room().activeMode().prepareMatch(room());
}

} // namespace xbf::game
