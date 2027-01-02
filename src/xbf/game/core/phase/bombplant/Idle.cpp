#include "xbf/game/core/phase/bombplant/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void IdlePhase::on_entry() { MemberManager::restoreChosenTeams(room().id()); }

void IdlePhase::on_running() {
    mCountdown.tick(room());
    gameEvents::phaseTicked().emit(room().id());
    transitions();
}

// Of the room's mode: it may have been changed since this phase began.
void IdlePhase::on_exit() { room().activeMode().prepareMatch(room()); }

void IdlePhase::transitions() {
    // Not straight to Buying: PreRoundStart teleports to the spawns and sets is_alive, team tags and the freeze. Without
    // them round 1 would end at once. It switches to Buying on the next tick.
    // The room's mode may have been changed since this phase began.
    if (mCountdown.left() <= 0) room().phases().updatePhase(room().activeMode().createForceStartPhase());
}

} // namespace xbf::game
