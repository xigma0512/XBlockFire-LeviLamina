#include "xbf/game/core/phase/deathmatch/Gameover.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/MapRotation.h"
#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

namespace xbf::game {

void DeathmatchGameOverPhase::on_entry() {
    auto winner = DeathmatchState::getWinner(room().variables());

    PhaseHelpers::playResultSound(room(), winner, true);

    auto scores = DeathmatchState::getScores(room().variables());
    gameEvents::matchFinished().emit({
        .room          = room().id(),
        // Spectator: never set.
        .winner        = winner == TeamEnum::Spectator ? std::nullopt : std::optional{winner},
        .attackerScore = scores.attacker,
        .defenderScore = scores.defender,
    });
    mCurrentTick = std::max(mCurrentTick, MapVote::ticksNeeded(room().id()));
}

void DeathmatchGameOverPhase::on_running() {
    mCurrentTick--;
    gameEvents::phaseTicked().emit(room().id());
    if (mCurrentTick <= 0) room().phases().updatePhase(std::make_unique<DeathmatchIdlePhase>());
}

void DeathmatchGameOverPhase::on_exit() {
    PhaseHelpers::returnPlayersToLobby(room());
    MapRotation::advance(room());
}

} // namespace xbf::game
