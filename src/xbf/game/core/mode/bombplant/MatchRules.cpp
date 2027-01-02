#include "xbf/game/core/mode/bombplant/MatchRules.h"

#include <algorithm>
#include <cstdlib>

namespace xbf::game::MatchRules {

bool isOvertime(Rules const& rules, int attackerScore, int defenderScore) {
    return rules.overtime && std::min(attackerScore, defenderScore) >= rules.winningScore - 1;
}

std::optional<TeamEnum> winner(Rules const& rules, int attackerScore, int defenderScore) {
    int  best  = std::max(attackerScore, defenderScore);
    bool isWon = isOvertime(rules, attackerScore, defenderScore)
                   ? best >= rules.overtimeMaxScore() || std::abs(attackerScore - defenderScore) >= rules.OVERTIME_LEAD
                   : best >= rules.winningScore;
    if (!isWon) return std::nullopt;
    return attackerScore > defenderScore ? TeamEnum::Attacker : TeamEnum::Defender;
}

bool switchesSides(Rules const& rules, int attackerScore, int defenderScore) {
    return attackerScore + defenderScore == rules.switchSidesAfter() || isOvertime(rules, attackerScore, defenderScore);
}

bool switchesSidesAfter(Rules const& rules, int round) { return round == rules.switchSidesAfter() || overtimeRound(rules, round + 1) > 0; }

int roundOfHalf(Rules const& rules, int attackerScore, int defenderScore) {
    int rounds = attackerScore + defenderScore;
    return (rounds < rules.switchSidesAfter() ? rounds : rounds - rules.switchSidesAfter()) + 1;
}

int overtimeRound(Rules const& rules, int round) {
    return rules.overtime ? std::max(0, round - 2 * (rules.winningScore - 1)) : 0;
}

bool overtimeBegins(Rules const& rules, int attackerScore, int defenderScore) {
    return isOvertime(rules, attackerScore, defenderScore) && attackerScore == defenderScore && attackerScore == rules.winningScore - 1;
}

bool isFirstRound(Rules const& rules, int attackerScore, int defenderScore) {
    return roundOfHalf(rules, attackerScore, defenderScore) == 1 || overtimeBegins(rules, attackerScore, defenderScore);
}

} // namespace xbf::game::MatchRules
