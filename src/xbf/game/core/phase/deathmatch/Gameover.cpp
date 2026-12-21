#include "xbf/game/core/phase/deathmatch/Gameover.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/results/MatchResults.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"

namespace xbf::game {

namespace {
constexpr const char* ROUND_END_SOUND_ID = "mob.wolf.whine";
} // namespace

void DeathmatchGameOverPhase::on_entry() {
    mCurrentTick = DeathmatchConfig::GAMEOVER_TIME;
    auto winner  = DeathmatchState::getWinner();

    Sound::playTo(ROUND_END_SOUND_ID, MemberManager::getPlayers(), SoundOptions{.volume = 1.0f, .pitch = 0.8f});
    // getWinner() yields Spectator when never set (the original's `undefined` only before the first reset).
    if (winner != TeamEnum::Spectator) UiStateManager::setRoundEndMessage(winner, true);

    PhaseHelpers::playRoundResultSounds(winner);

    auto scores = DeathmatchState::getScores();
    MatchResults::show({
        .winner        = winner == TeamEnum::Spectator ? std::nullopt : std::optional{winner},
        .attackerScore = scores.attacker,
        .defenderScore = scores.defender,
    });
}

void DeathmatchGameOverPhase::on_running() {
    mCurrentTick--;
    mHud.update();
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<DeathmatchIdlePhase>());
}

void DeathmatchGameOverPhase::on_exit() { PhaseHelpers::returnPlayersToLobby(); }

} // namespace xbf::game
