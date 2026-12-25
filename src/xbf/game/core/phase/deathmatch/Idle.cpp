#include "xbf/game/core/phase/deathmatch/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void DeathmatchIdlePhase::on_entry() { MemberManager::restoreChosenTeams(); }

void DeathmatchIdlePhase::on_running() {
    PhaseHelpers::tickWaitingCountdown(mCurrentTick, DeathmatchConfig::IDLE_TIME);
    gameEvents::phaseTicked().emit();
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

// Of the room's mode: it may have been changed since this phase began.
void DeathmatchIdlePhase::on_exit() { gameroom().activeMode().prepareMatch(); }

} // namespace xbf::game
