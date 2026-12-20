#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/Action.h"

#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Gameover.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game {

namespace {
constexpr const char* THIRTY_SEC_LEFT_SOUND_ID = "xblockfire.30_sec_left";

enum class EndReason {
    None,
    TimeUp,
    AttackerEliminated,
    AttackerDisconnect,
    DefenderEliminated,
    DefenderDisconnect,
};

void voiceBroadcast(int currentTick) {
    if (currentTick == 30 * 20) Sound::playTo(THIRTY_SEC_LEFT_SOUND_ID, MemberManager::getPlayers());
}
} // namespace

void ActionPhase::on_entry() { mCurrentTick = BombPlantConfig::ACTION_TIME; }

void ActionPhase::on_running() {
    mCurrentTick--;
    voiceBroadcast(mCurrentTick);
    mHud.update();
    transitions();
}

void ActionPhase::transitions() {
    if (PhaseManager::isPhaseTransitioning()) return;

    EndReason endReason = EndReason::None;

    auto attackers = MemberManager::getPlayers({.team = TeamEnum::Attacker});
    auto defenders = MemberManager::getPlayers({.team = TeamEnum::Defender});

    auto attackersAlive = MemberManager::getPlayers({.team = TeamEnum::Attacker, .is_alive = true});
    auto defendersAlive = MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true});

    // Later assignments override earlier ones (time-up has the highest priority).
    if (attackersAlive.empty()) endReason = EndReason::AttackerEliminated;
    if (defendersAlive.empty()) endReason = EndReason::DefenderEliminated;
    if (attackers.empty()) endReason = EndReason::AttackerDisconnect;
    if (defenders.empty()) endReason = EndReason::DefenderDisconnect;
    if (mCurrentTick <= 0) endReason = EndReason::TimeUp;

    if (endReason == EndReason::None) return;

    TeamEnum winner     = TeamEnum::Defender;
    bool     isGameOver = false;
    switch (endReason) {
    case EndReason::TimeUp: winner = TeamEnum::Defender; isGameOver = false; break;
    case EndReason::AttackerEliminated: winner = TeamEnum::Defender; isGameOver = false; break;
    case EndReason::AttackerDisconnect: winner = TeamEnum::Defender; isGameOver = true; break;
    case EndReason::DefenderEliminated: winner = TeamEnum::Attacker; isGameOver = false; break;
    case EndReason::DefenderDisconnect: winner = TeamEnum::Attacker; isGameOver = true; break;
    case EndReason::None: break;
    }

    UiStateManager::setRoundEndMessage(winner, isGameOver);

    setVariable("round_winner", toString(winner));
    if (isGameOver) setVariable("winner", toString(winner));

    // The next phase is constructed before updatePhase, like the original generator call.
    if (isGameOver) PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
    else PhaseManager::updatePhase(std::make_unique<RoundEndPhase>());
}

} // namespace xbf::game
