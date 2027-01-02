#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"

#include "xbf/api/Server.h"

#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/Room.h"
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

void switchSide(Room& room) {
    MemberManager::switchSides();
    for (auto* player : MemberManager::getPlayers()) {
        // not alive: PreRoundStart then gives the starting equipment of the new side
        if (MemberManager::getPlayerTeam(*player) != TeamEnum::Spectator) prop::setAlive(*player, false);
    }

    auto&  variables      = room.variables();
    double attacker_score = variables.number("attacker_score", 0);
    double defender_score = variables.number("defender_score", 0);

    variables.set("attacker_score", defender_score);
    variables.set("defender_score", attacker_score);

    xbf::logger().info("BombPlant: sides switched (attacker {} : {} defender)", defender_score, attacker_score);
    Sound::playTo(
        SWITCH_SIDE_SOUND_ID,
        MemberManager::getPlayers(),
        SoundOptions{.volume = 1.0f, .pitch = 0.8f}
    );
    gameEvents::matchNotice().emit({room.id(), MatchNoticeEvent::Kind::News, cat(FC::Gold, L::translate("game.switch_side.title")), BombPlantConfig::newsTime()});
}

void processWinner(Variables& variables) {
    auto winnerTeam = PhaseHelpers::variableTeam(variables, "round_winner");
    if (winnerTeam == TeamEnum::Attacker) {
        variables.set("attacker_score", variables.number("attacker_score", 0) + 1);
    } else if (winnerTeam == TeamEnum::Defender) {
        variables.set("defender_score", variables.number("defender_score", 0) + 1);
    }
}

std::optional<TeamEnum> matchWinner(Variables const& variables) {
    return MatchRules::winner((int)variables.number("attacker_score", 0), (int)variables.number("defender_score", 0));
}
} // namespace

void endRound(Room& room, RoundDecidedEvent const& result) {
    gameEvents::roundDecided().emit(result);
    room.variables().set("round_winner", toString(result.winner));
    if (result.matchOver) {
        room.variables().set("winner", toString(result.winner));
        room.phases().updatePhase(std::make_unique<GameOverPhase>());
    } else {
        room.phases().updatePhase(std::make_unique<RoundEndPhase>());
    }
}

void RoundEndPhase::on_entry() {
    processWinner(room().variables());
    if (matchWinner(room().variables())) return; // the sound of the match follows at once
    if (auto winner = PhaseHelpers::variableTeam(room().variables(), "round_winner")) PhaseHelpers::playResultSound(*winner, false);
}

void RoundEndPhase::on_running() {
    mCurrentTick--;
    gameEvents::phaseTicked().emit(room().id());
    transitions();
}

void RoundEndPhase::transitions() {
    if (auto winner = matchWinner(room().variables())) {
        room().variables().set("winner", toString(*winner));
        room().phases().updatePhase(std::make_unique<GameOverPhase>());
        return;
    }

    if (mCurrentTick <= 0) {
        int attackerScore = (int)room().variables().number("attacker_score", 0);
        int defenderScore = (int)room().variables().number("defender_score", 0);
        if (MatchRules::switchesSides(attackerScore, defenderScore)) {
            switchSide(room());
        }

        room().phases().updatePhase(std::make_unique<PreRoundStartPhase>());
    }
}

} // namespace xbf::game
