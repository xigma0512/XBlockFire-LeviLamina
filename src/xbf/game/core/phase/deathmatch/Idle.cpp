#include "xbf/game/core/phase/deathmatch/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void DeathmatchIdlePhase::on_entry() { MemberManager::restoreChosenTeams(room().id()); }

void DeathmatchIdlePhase::on_running() {
    mCountdown.tick(room());
    gameEvents::phaseTicked().emit(room().id());
    // The room's mode may have been changed since this phase began.
    if (mCountdown.left() <= 0) room().phases().updatePhase(room().activeMode().createForceStartPhase());
}

// Of the room's mode: it may have been changed since this phase began.
void DeathmatchIdlePhase::on_exit() { room().activeMode().prepareMatch(room()); }

} // namespace xbf::game
