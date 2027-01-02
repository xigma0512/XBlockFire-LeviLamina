#include "xbf/game/core/phase/bombplant/Gameover.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/MapRotation.h"
#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/Idle.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Variable.h"

#include "ll/api/io/Logger.h"

namespace xbf::game {

void GameOverPhase::on_entry() {
    auto winner        = PhaseHelpers::variableTeam(room().variables(), "winner");
    int  attackerScore = (int)room().variables().number("attacker_score", 0);
    int  defenderScore = (int)room().variables().number("defender_score", 0);
    xbf::logger().info(
        "BombPlant: game over, winner {} (attacker {} : {} defender)", winner ? toString(*winner) : "none",
        attackerScore, defenderScore
    );

    if (winner) PhaseHelpers::playResultSound(room(), *winner, true);
    gameEvents::matchFinished().emit({
        .room          = room().id(),
        .winner        = winner,
        .attackerScore = attackerScore,
        .defenderScore = defenderScore,
        .bombPlant     = true,
    });
    mCurrentTick = std::max(mCurrentTick, MapVote::ticksNeeded(room().id()));
}

void GameOverPhase::on_running() {
    mCurrentTick--;
    gameEvents::phaseTicked().emit(room().id());
    transitions();
}

void GameOverPhase::on_exit() {
    room().c4().reset();
    PhaseHelpers::returnPlayersToLobby(room());
    MapRotation::advance(room());
}

void GameOverPhase::transitions() {
    if (mCurrentTick <= 0) room().phases().updatePhase(std::make_unique<IdlePhase>());
}

} // namespace xbf::game
