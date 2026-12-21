#include "xbf/game/core/phase/deathmatch/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

namespace {
void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) LoadoutManager::initialize(*player);
}

void initializeVariables() { DeathmatchState::reset(MemberManager::getPlayers()); }
} // namespace

void DeathmatchIdlePhase::on_entry() {
    mCurrentTick = COUNTDOWN_TIME;
    MemberManager::restoreChosenTeams();
}

void DeathmatchIdlePhase::on_running() {
    PhaseHelpers::tickWaitingCountdown(mCurrentTick, COUNTDOWN_TIME);
    mHud.update();
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

void DeathmatchIdlePhase::on_exit() {
    MemberManager::assignTeams();
    initializePlayers();
    initializeVariables();
}

} // namespace xbf::game
