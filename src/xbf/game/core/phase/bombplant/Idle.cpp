#include "xbf/game/core/phase/bombplant/Idle.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/hud/views/WaitingView.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game {

namespace {
void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) {
        LoadoutManager::initialize(*player);
        HotbarManager::sendHotbar(*player, HotbarTemplate::initSpawn());
    }

    PhaseHelpers::giveDefusers();
}

void initializeVariable() {
    resetVariables();
    MatchStats::reset();
    setVariable("attacker_score", 0);
    setVariable("defender_score", 0);
    for (auto* player : MemberManager::getPlayers()) {
        auto name = xbf::nameOf(*player);
        setVariable(name + ".kills", 0);
        setVariable(name + ".deaths", 0);
    }
}
} // namespace

void IdlePhase::on_entry() { MemberManager::restoreChosenTeams(); }

void IdlePhase::on_running() {
    PhaseHelpers::tickWaitingCountdown(mCurrentTick, BombPlantConfig::IDLE_TIME);
    WaitingView::update();
    transitions();
}

void IdlePhase::on_exit() {
    MemberManager::assignTeams();
    initializePlayers();
    initializeVariable();
}

void IdlePhase::transitions() {
    // Not straight to Buying: PreRoundStart teleports to the spawns and sets is_alive, team tags and the freeze. Without
    // them round 1 would end at once. It switches to Buying on the next tick.
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

} // namespace xbf::game
