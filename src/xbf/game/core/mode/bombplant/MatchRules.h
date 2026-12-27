#pragma once

#include "xbf/game/player/TeamEnum.h"

#include <optional>

// What the score of a bomb plant match means, by the rules of this match (BombPlantConfig::rules()). The score belongs to the players: it changes sides with them.
namespace xbf::game::MatchRules {

// From one round before the victory of both teams on (4:4), unless there is no overtime.
bool isOvertime(int attackerScore, int defenderScore);

// The team that has won the match.
std::optional<TeamEnum> winner(int attackerScore, int defenderScore);

// Between the last round and the next one, at this score.
bool switchesSides(int attackerScore, int defenderScore);

// The same before the result of this round (from 1 in the match) is known.
bool switchesSidesAfter(int round);

// The number of the next round, from 1 in each of the two halves. The overtime counts on.
int roundOfHalf(int attackerScore, int defenderScore);

// The number of this round (from 1 in the match) within the overtime, or 0 before it. While a round ends, the score already
// counts it: isOvertime() is then true after the last round before the overtime.
int overtimeRound(int round);

// The next round is the first one of the overtime.
bool overtimeBegins(int attackerScore, int defenderScore);

// The next round is the first one of the match, of the second half or of the overtime.
bool isFirstRound(int attackerScore, int defenderScore);

} // namespace xbf::game::MatchRules
