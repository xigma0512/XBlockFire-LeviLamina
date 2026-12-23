#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"

#include "xbf/api/Math.h"
#include "xbf/api/Server.h"

#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Gameover.h"
#include "xbf/game/core/phase/bombplant/PreRoundStart.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/hud/views/ActionView.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

#include "ll/api/io/Logger.h"

namespace xbf::game {

namespace {
constexpr const char* SWITCH_SIDE_SOUND_ID = "beacon.activate";

void announceSides(const char* titleKey) {
    xbf::logger().info(
        "BombPlant: {} (attacker {} : {} defender)", titleKey, variableNumber("attacker_score", 0),
        variableNumber("defender_score", 0)
    );
    Sound::playTo(
        SWITCH_SIDE_SOUND_ID,
        MemberManager::getPlayers(),
        SoundOptions{.volume = 1.0f, .pitch = 0.8f}
    );
    UiStateManager::setNotifyMessage(cat(FC::Gold, L::translate(titleKey)), 20 * 20);
}

void switchSide(const char* titleKey) {
    for (auto* player : MemberManager::getPlayers()) {
        auto playerTeam = MemberManager::getPlayerTeam(*player);
        if (playerTeam == TeamEnum::Spectator) continue;
        MemberManager::setPlayerTeam(*player, playerTeam == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker);
        // not alive: PreRoundStart then gives the starting equipment of the new side
        prop::setAlive(*player, false);
    }

    double attacker_score = variableNumber("attacker_score", 0);
    double defender_score = variableNumber("defender_score", 0);

    setVariable("attacker_score", defender_score);
    setVariable("defender_score", attacker_score);

    announceSides(titleKey);
}

void processWinner() {
    auto winnerTeam = PhaseHelpers::variableTeam("round_winner");
    if (winnerTeam == TeamEnum::Attacker) {
        setVariable("attacker_score", variableNumber("attacker_score", 0) + 1);
    } else if (winnerTeam == TeamEnum::Defender) {
        setVariable("defender_score", variableNumber("defender_score", 0) + 1);
    }
}

std::optional<TeamEnum> matchWinner() {
    if (variableNumber("defender_score", 0) >= BombPlantConfig::WINNING_SCORE) return TeamEnum::Defender;
    if (variableNumber("attacker_score", 0) >= BombPlantConfig::WINNING_SCORE) return TeamEnum::Attacker;
    return std::nullopt;
}
} // namespace

void endRound(TeamEnum winner, bool matchOver) {
    UiStateManager::setRoundEndMessage(winner, matchOver);
    setVariable("round_winner", toString(winner));
    if (matchOver) {
        setVariable("winner", toString(winner));
        PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
    } else {
        PhaseManager::updatePhase(std::make_unique<RoundEndPhase>());
    }
}

void RoundEndPhase::on_entry() {
    processWinner();
    if (matchWinner()) return; // the sound of the match follows at once
    if (auto winner = PhaseHelpers::variableTeam("round_winner")) PhaseHelpers::playResultSound(*winner, false);
}

void RoundEndPhase::on_running() {
    mCurrentTick--;
    ActionView::update();
    transitions();
}

void RoundEndPhase::transitions() {
    if (auto winner = matchWinner()) {
        setVariable("winner", toString(*winner));
        PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
        return;
    }

    if (mCurrentTick <= 0) {
        double attackerScore = variableNumber("attacker_score", 0);
        double defenderScore = variableNumber("defender_score", 0);

        constexpr int kLast = BombPlantConfig::WINNING_SCORE - 1;
        if (attackerScore == kLast && defenderScore == kLast) {
            // deciding round: which team attacks is drawn at random
            if (math::random() < 0.5) switchSide("game.decider.switch");
            else announceSides("game.decider.keep");
        } else if (attackerScore + defenderScore == BombPlantConfig::SWITCH_SIDE_ROUNDS) {
            switchSide("game.switch_side.title");
        }

        PhaseManager::updatePhase(std::make_unique<PreRoundStartPhase>());
    }
}

} // namespace xbf::game
