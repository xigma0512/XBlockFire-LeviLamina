#pragma once

#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/settings/MatchSettings.h"

#include <optional>

// What the score of a bomb plant match means, by the rules of the match (Room::rules()). The score belongs to the players: it changes sides with them.
namespace xbf::game::MatchRules {

using Rules = MatchSettings::BombPlantRules;

// From one round before the victory of both teams on (4:4), unless there is no overtime.
bool isOvertime(Rules const& rules, int attackerScore, int defenderScore);

// The team that has won the match.
std::optional<TeamEnum> winner(Rules const& rules, int attackerScore, int defenderScore);

// Between the last round and the next one, at this score.
bool switchesSides(Rules const& rules, int attackerScore, int defenderScore);

// The same before the result of this round (from 1 in the match) is known.
bool switchesSidesAfter(Rules const& rules, int round);

// The number of the next round, from 1 in each of the two halves. The overtime counts on.
int roundOfHalf(Rules const& rules, int attackerScore, int defenderScore);

// The number of this round (from 1 in the match) within the overtime, or 0 before it. While a round ends, the score already
// counts it: isOvertime() is then true after the last round before the overtime.
int overtimeRound(Rules const& rules, int round);

// The next round is the first one of the overtime.
bool overtimeBegins(Rules const& rules, int attackerScore, int defenderScore);

// The next round is the first one of the match, of the second half or of the overtime.
bool isFirstRound(Rules const& rules, int attackerScore, int defenderScore);

} // namespace xbf::game::MatchRules
