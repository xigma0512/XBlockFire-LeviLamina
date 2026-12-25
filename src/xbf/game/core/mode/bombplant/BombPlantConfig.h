#pragma once

namespace xbf::game::BombPlantConfig {

// Times in ticks.
inline constexpr int IDLE_TIME       = 20 * 20;
inline constexpr int BUYING_TIME     = 10 * 20;
// The first round of the match, of the second half and of the overtime.
inline constexpr int FIRST_BUYING_TIME = 20 * 20;
// "Sides switched" and "overtime", from the start of the buying phase: has to be gone before the shortest one ends.
inline constexpr int NEWS_TIME = 6 * 20;
static_assert(NEWS_TIME < BUYING_TIME);
// The shop stays open this long after the buying phase, until the player moves further than the range (blocks; teammates
// push each other a little) or uses an item. See LateShop.h.
inline constexpr int    LATE_SHOP_TIME  = 20 * 20;
inline constexpr double LATE_SHOP_RANGE = 1.0;
inline constexpr int ACTION_TIME     = 120 * 20;
inline constexpr int C4_PLANTED_TIME = 50 * 20;
inline constexpr int ROUND_END_TIME  = 6 * 20;
inline constexpr int GAMEOVER_TIME   = 10 * 20;
inline constexpr int WINNING_SCORE   = 5;
// Sides are swapped after this many rounds, and before every round of the overtime, see MatchRules.h.
inline constexpr int SWITCH_SIDE_ROUNDS = WINNING_SCORE - 1;
// Overtime: this many points ahead win, or the first team with the highest score.
inline constexpr int OVERTIME_LEAD      = 2;
inline constexpr int OVERTIME_MAX_SCORE = 10;

} // namespace xbf::game::BombPlantConfig
