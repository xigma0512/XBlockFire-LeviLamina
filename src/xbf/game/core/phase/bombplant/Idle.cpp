#include "xbf/game/core/phase/bombplant/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void IdlePhase::on_entry() { MemberManager::restoreChosenTeams(); }

void IdlePhase::on_running() {
    PhaseHelpers::tickWaitingCountdown(mCurrentTick, BombPlantConfig::IDLE_TIME);
    gameEvents::phaseTicked().emit();
    transitions();
}

// Of the room's mode: it may have been changed since this phase began.
void IdlePhase::on_exit() { gameroom().activeMode().prepareMatch(); }

void IdlePhase::transitions() {
    // Not straight to Buying: PreRoundStart teleports to the spawns and sets is_alive, team tags and the freeze. Without
    // them round 1 would end at once. It switches to Buying on the next tick.
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

} // namespace xbf::game
