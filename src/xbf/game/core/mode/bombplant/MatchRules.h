#pragma once

#include "xbf/game/player/TeamEnum.h"

#include <optional>

// What the score of a bomb plant match means. The score belongs to the players: it changes sides with them.
namespace xbf::game::MatchRules {

// From 4:4 on.
bool isOvertime(int attackerScore, int defenderScore);

// The team that has won the match.
std::optional<TeamEnum> winner(int attackerScore, int defenderScore);

// Between the last round and the next one, at this score.
bool switchesSides(int attackerScore, int defenderScore);

// The next round is the first one of the match, of the second half or of the overtime.
bool isFirstRound(int attackerScore, int defenderScore);

} // namespace xbf::game::MatchRules
