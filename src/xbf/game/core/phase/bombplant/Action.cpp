#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/Action.h"

#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Gameover.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

#include <optional>

namespace xbf::game {

namespace {
constexpr const char* THIRTY_SEC_LEFT_SOUND_ID = "xblockfire.30_sec_left";

void voiceBroadcast(int currentTick) {
    if (currentTick == 30 * 20) Sound::playTo(THIRTY_SEC_LEFT_SOUND_ID, MemberManager::getPlayers());
}
} // namespace

void ActionPhase::on_entry() {
    mCurrentTick = BombPlantConfig::ACTION_TIME;
    UiStateManager::setPhaseMessage(L::translate("round.start"), 3 * 20);
}

void ActionPhase::on_running() {
    mCurrentTick--;
    voiceBroadcast(mCurrentTick);
    mHud.update();
    transitions();
}

void ActionPhase::on_exit() { LateShop::closeAll(); }

void ActionPhase::transitions() {
    if (PhaseManager::isPhaseTransitioning()) return;

    std::optional<TeamEnum> roundWinner;
    bool                    isGameOver = false;

    // Later conditions override earlier ones (time-up has the highest priority).
    if (MemberManager::getPlayers({.team = TeamEnum::Attacker, .is_alive = true}).empty()) roundWinner = TeamEnum::Defender;
    if (MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true}).empty()) roundWinner = TeamEnum::Attacker;
    // A whole team has left: the match is over.
    if (MemberManager::getPlayers({.team = TeamEnum::Attacker}).empty()) {
        roundWinner = TeamEnum::Defender;
        isGameOver  = true;
    }
    if (MemberManager::getPlayers({.team = TeamEnum::Defender}).empty()) {
        roundWinner = TeamEnum::Attacker;
        isGameOver  = true;
    }
    if (mCurrentTick <= 0) {
        roundWinner = TeamEnum::Defender;
        isGameOver  = false;
    }

    if (!roundWinner) return;
    TeamEnum winner = *roundWinner;

    UiStateManager::setRoundEndMessage(winner, isGameOver);

    setVariable("round_winner", toString(winner));
    if (isGameOver) setVariable("winner", toString(winner));

    // The next phase is constructed before updatePhase, like the original generator call.
    if (isGameOver) PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
    else PhaseManager::updatePhase(std::make_unique<RoundEndPhase>());
}

} // namespace xbf::game
