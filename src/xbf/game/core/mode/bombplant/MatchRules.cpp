#include "xbf/game/core/mode/bombplant/MatchRules.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include <algorithm>
#include <cstdlib>

namespace xbf::game::MatchRules {

using BombPlantConfig::rules;

bool isOvertime(int attackerScore, int defenderScore) {
    return rules().overtime && std::min(attackerScore, defenderScore) >= rules().winningScore - 1;
}

std::optional<TeamEnum> winner(int attackerScore, int defenderScore) {
    int  best  = std::max(attackerScore, defenderScore);
    bool isWon = isOvertime(attackerScore, defenderScore)
                   ? best >= rules().overtimeMaxScore() || std::abs(attackerScore - defenderScore) >= rules().OVERTIME_LEAD
                   : best >= rules().winningScore;
    if (!isWon) return std::nullopt;
    return attackerScore > defenderScore ? TeamEnum::Attacker : TeamEnum::Defender;
}

bool switchesSides(int attackerScore, int defenderScore) {
    return attackerScore + defenderScore == rules().switchSidesAfter() || isOvertime(attackerScore, defenderScore);
}

bool switchesSidesAfter(int round) { return round == rules().switchSidesAfter() || overtimeRound(round + 1) > 0; }

int roundOfHalf(int attackerScore, int defenderScore) {
    int rounds = attackerScore + defenderScore;
    return (rounds < rules().switchSidesAfter() ? rounds : rounds - rules().switchSidesAfter()) + 1;
}

int overtimeRound(int round) {
    return rules().overtime ? std::max(0, round - 2 * (rules().winningScore - 1)) : 0;
}

bool overtimeBegins(int attackerScore, int defenderScore) {
    return isOvertime(attackerScore, defenderScore) && attackerScore == defenderScore && attackerScore == rules().winningScore - 1;
}

bool isFirstRound(int attackerScore, int defenderScore) {
    return roundOfHalf(attackerScore, defenderScore) == 1 || overtimeBegins(attackerScore, defenderScore);
}

} // namespace xbf::game::MatchRules
