#include "xbf/game/core/phase/deathmatch/Gameover.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/MapRotation.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void DeathmatchGameOverPhase::on_entry() {
    auto winner = DeathmatchState::getWinner();

    PhaseHelpers::playResultSound(winner, true);

    auto scores = DeathmatchState::getScores();
    gameEvents::matchFinished().emit({
        // Spectator: never set.
        .winner        = winner == TeamEnum::Spectator ? std::nullopt : std::optional{winner},
        .attackerScore = scores.attacker,
        .defenderScore = scores.defender,
    });
}

void DeathmatchGameOverPhase::on_running() {
    mCurrentTick--;
    gameEvents::phaseTicked().emit();
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<DeathmatchIdlePhase>());
}

void DeathmatchGameOverPhase::on_exit() {
    PhaseHelpers::returnPlayersToLobby();
    MapRotation::advance();
}

} // namespace xbf::game
