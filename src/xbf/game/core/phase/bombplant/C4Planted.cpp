#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/C4Planted.h"

#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Gameover.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game {

void C4PlantedPhase::on_entry() {
    std::string text = cat(FC::Bold, FC::Red, L::translate("c4.planted.title"));
    UiStateManager::setNotifyMessage(text, 6 * 20);
}

void C4PlantedPhase::on_running() {
    mCurrentTick--;
    mHud.update();

    checkGameover();
}

void C4PlantedPhase::checkGameover() {
    if (PhaseManager::isPhaseTransitioning()) return;

    enum class EndReason { None, TimeUp, DefenderEliminated, DefenderDisconnect };
    EndReason endReason = EndReason::None;

    auto defenders      = MemberManager::getPlayers({.team = TeamEnum::Defender});
    auto defendersAlive = MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true});

    if (defendersAlive.empty()) endReason = EndReason::DefenderEliminated;
    if (defenders.empty()) endReason = EndReason::DefenderDisconnect;
    if (mCurrentTick <= 0) endReason = EndReason::TimeUp;

    if (endReason == EndReason::None) return;

    // Winner is always the attackers; only Defender-Disconnect ends the whole game.
    TeamEnum winner     = TeamEnum::Attacker;
    bool     isGameOver = endReason == EndReason::DefenderDisconnect;

    UiStateManager::setRoundEndMessage(winner, isGameOver);

    setVariable("round_winner", toString(winner));
    if (isGameOver) setVariable("winner", toString(winner));

    if (isGameOver) PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
    else PhaseManager::updatePhase(std::make_unique<RoundEndPhase>());
}

} // namespace xbf::game
