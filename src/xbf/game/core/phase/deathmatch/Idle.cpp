#include "xbf/game/core/phase/deathmatch/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/views/WaitingView.h"

namespace xbf::game {

void DeathmatchIdlePhase::on_entry() { MemberManager::restoreChosenTeams(); }

void DeathmatchIdlePhase::on_running() {
    PhaseHelpers::tickWaitingCountdown(mCurrentTick, DeathmatchConfig::IDLE_TIME);
    WaitingView::update();
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

void DeathmatchIdlePhase::on_exit() {
    MemberManager::assignTeams();
    auto players = MemberManager::getPlayers();
    for (auto* player : players) LoadoutManager::initialize(*player);
    DeathmatchState::reset(players);
}

} // namespace xbf::game
