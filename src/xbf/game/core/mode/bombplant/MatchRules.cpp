#include "xbf/game/core/mode/bombplant/MatchRules.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include <algorithm>
#include <cstdlib>

namespace xbf::game::MatchRules {

using namespace BombPlantConfig;

bool isOvertime(int attackerScore, int defenderScore) { return std::min(attackerScore, defenderScore) >= WINNING_SCORE - 1; }

std::optional<TeamEnum> winner(int attackerScore, int defenderScore) {
    int  best  = std::max(attackerScore, defenderScore);
    bool isWon = isOvertime(attackerScore, defenderScore)
                   ? best >= OVERTIME_MAX_SCORE || std::abs(attackerScore - defenderScore) >= OVERTIME_LEAD
                   : best >= WINNING_SCORE;
    if (!isWon) return std::nullopt;
    return attackerScore > defenderScore ? TeamEnum::Attacker : TeamEnum::Defender;
}

bool switchesSides(int attackerScore, int defenderScore) {
    return attackerScore + defenderScore == SWITCH_SIDE_ROUNDS || isOvertime(attackerScore, defenderScore);
}

bool isFirstRound(int attackerScore, int defenderScore) {
    int rounds = attackerScore + defenderScore;
    return rounds == 0 || rounds == SWITCH_SIDE_ROUNDS || (isOvertime(attackerScore, defenderScore) && rounds == 2 * SWITCH_SIDE_ROUNDS);
}

} // namespace xbf::game::MatchRules
