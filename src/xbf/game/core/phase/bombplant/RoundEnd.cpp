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
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

#include "ll/api/io/Logger.h"

namespace xbf::game {

namespace {
constexpr const char* ROUND_END_SOUND_ID  = "mob.wolf.whine";
constexpr const char* SWITCH_SIDE_SOUND_ID = "beacon.activate";
constexpr const char* ROUND_WIN_SOUND_ID  = "random.levelup";
constexpr const char* ROUND_LOSE_SOUND_ID = "respawn_anchor.deplete";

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
    UiStateManager::setNotifyMessage(cat(FC::Bold, FC::Gold, "<<", L::translate(titleKey), ">>"), 20 * 20);
}

void switchSide(const char* titleKey) {
    for (auto* player : MemberManager::getPlayers()) {
        auto playerTeam = MemberManager::getPlayerTeam(*player);
        if (playerTeam == TeamEnum::Spectator) continue; // PORT-FIX: the original turned spectators into Attackers
        MemberManager::setPlayerTeam(*player, playerTeam == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker);
        // clear players inventory
        prop::setAlive(*player, false);
    }

    double attacker_score = variableNumber("attacker_score", 0);
    double defender_score = variableNumber("defender_score", 0);

    setVariable("attacker_score", defender_score);
    setVariable("defender_score", attacker_score);

    announceSides(titleKey);
}

void playRoundResultSounds() {
    auto winnerTeam = PhaseHelpers::variableTeam("round_winner");
    if (!winnerTeam) return;

    TeamEnum loserTeam = *winnerTeam == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
    Sound::playTo(
        ROUND_WIN_SOUND_ID,
        MemberManager::getPlayers({.team = *winnerTeam}),
        SoundOptions{.volume = 1.0f, .pitch = 1.2f}
    );
    Sound::playTo(
        ROUND_LOSE_SOUND_ID,
        MemberManager::getPlayers({.team = loserTeam}),
        SoundOptions{.volume = 1.0f, .pitch = 0.8f}
    );
}

void processWinner() {
    auto winnerTeam = PhaseHelpers::variableTeam("round_winner");
    if (winnerTeam == TeamEnum::Attacker) {
        setVariable("attacker_score", variableNumber("attacker_score", 0) + 1);
    } else if (winnerTeam == TeamEnum::Defender) {
        setVariable("defender_score", variableNumber("defender_score", 0) + 1);
    }
}
} // namespace

void RoundEndPhase::on_entry() {
    mCurrentTick = BombPlantConfig::ROUND_END_TIME;
    processWinner();
    playRoundResultSounds();
    Sound::playTo(
        ROUND_END_SOUND_ID,
        MemberManager::getPlayers(),
        SoundOptions{.volume = 1.0f, .pitch = 0.8f}
    );
}

void RoundEndPhase::on_running() {
    mCurrentTick--;
    mHud.update();
    transitions();
}

void RoundEndPhase::transitions() {
    double attackerScore = variableNumber("attacker_score", 0);
    double defenderScore = variableNumber("defender_score", 0);

    std::optional<TeamEnum> winner;
    if (attackerScore >= BombPlantConfig::WINNING_SCORE) winner = TeamEnum::Attacker;
    if (defenderScore >= BombPlantConfig::WINNING_SCORE) winner = TeamEnum::Defender;

    if (winner) {
        setVariable("winner", toString(*winner));
        PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
        return;
    }

    if (mCurrentTick <= 0) {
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
