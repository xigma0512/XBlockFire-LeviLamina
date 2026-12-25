#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"

#include "xbf/api/Server.h"

#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Gameover.h"
#include "xbf/game/core/phase/bombplant/PreRoundStart.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

#include "ll/api/io/Logger.h"

namespace xbf::game {

namespace {
constexpr const char* SWITCH_SIDE_SOUND_ID = "beacon.activate";

void switchSide(const char* titleKey) {
    MemberManager::switchSides();
    for (auto* player : MemberManager::getPlayers()) {
        // not alive: PreRoundStart then gives the starting equipment of the new side
        if (MemberManager::getPlayerTeam(*player) != TeamEnum::Spectator) prop::setAlive(*player, false);
    }

    double attacker_score = variableNumber("attacker_score", 0);
    double defender_score = variableNumber("defender_score", 0);

    setVariable("attacker_score", defender_score);
    setVariable("defender_score", attacker_score);

    xbf::logger().info("BombPlant: {} (attacker {} : {} defender)", titleKey, defender_score, attacker_score);
    Sound::playTo(
        SWITCH_SIDE_SOUND_ID,
        MemberManager::getPlayers(),
        SoundOptions{.volume = 1.0f, .pitch = 0.8f}
    );
    gameEvents::matchNotice().emit({MatchNoticeEvent::Kind::News, cat(FC::Gold, L::translate(titleKey)), BombPlantConfig::NEWS_TIME});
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
    return MatchRules::winner((int)variableNumber("attacker_score", 0), (int)variableNumber("defender_score", 0));
}
} // namespace

void endRound(RoundDecidedEvent const& result) {
    gameEvents::roundDecided().emit(result);
    setVariable("round_winner", toString(result.winner));
    if (result.matchOver) {
        setVariable("winner", toString(result.winner));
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
    gameEvents::phaseTicked().emit();
    transitions();
}

void RoundEndPhase::transitions() {
    if (auto winner = matchWinner()) {
        setVariable("winner", toString(*winner));
        PhaseManager::updatePhase(std::make_unique<GameOverPhase>());
        return;
    }

    if (mCurrentTick <= 0) {
        int attackerScore = (int)variableNumber("attacker_score", 0);
        int defenderScore = (int)variableNumber("defender_score", 0);
        if (MatchRules::switchesSides(attackerScore, defenderScore)) {
            bool overtimeBegins = MatchRules::isOvertime(attackerScore, defenderScore) && MatchRules::isFirstRound(attackerScore, defenderScore);
            switchSide(overtimeBegins ? "game.overtime.title" : "game.switch_side.title");
        }

        PhaseManager::updatePhase(std::make_unique<PreRoundStartPhase>());
    }
}

} // namespace xbf::game
