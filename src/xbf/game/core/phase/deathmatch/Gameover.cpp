#include "xbf/game/core/phase/deathmatch/Gameover.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/results/MatchResults.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/hud/views/DeathmatchActionView.h"

namespace xbf::game {

void DeathmatchGameOverPhase::on_entry() {
    auto winner = DeathmatchState::getWinner();

    // Spectator: never set.
    if (winner != TeamEnum::Spectator) UiStateManager::setRoundEndMessage(winner, true);

    PhaseHelpers::playResultSound(winner, true);

    auto scores = DeathmatchState::getScores();
    MatchResults::show({
        .winner        = winner == TeamEnum::Spectator ? std::nullopt : std::optional{winner},
        .attackerScore = scores.attacker,
        .defenderScore = scores.defender,
    });
}

void DeathmatchGameOverPhase::on_running() {
    mCurrentTick--;
    DeathmatchActionView::update();
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<DeathmatchIdlePhase>());
}

void DeathmatchGameOverPhase::on_exit() { PhaseHelpers::returnPlayersToLobby(); }

} // namespace xbf::game
