#pragma once

namespace xbf::game::BombPlantConfig {

// modules/core/gamemodes/BombPlant/BombPlantConfig.ts (ticks)
inline constexpr int IDLE_TIME       = 20 * 20;
inline constexpr int BUYING_TIME     = 10 * 20;
// The shop stays open this long after the buying phase, until the player moves further than the range (blocks; teammates
// push each other a little) or uses an item. See LateShop.h.
inline constexpr int    LATE_SHOP_TIME  = 20 * 20;
inline constexpr double LATE_SHOP_RANGE = 1.0;
inline constexpr int ACTION_TIME     = 120 * 20;
inline constexpr int C4_PLANTED_TIME = 50 * 20;
inline constexpr int ROUND_END_TIME  = 6 * 20;
inline constexpr int GAMEOVER_TIME   = 10 * 20;
inline constexpr int WINNING_SCORE   = 5;
// Sides are swapped once after this many rounds; at WINNING_SCORE-1 all (4:4) the last round's sides are random.
inline constexpr int SWITCH_SIDE_ROUNDS = WINNING_SCORE - 1;

} // namespace xbf::game::BombPlantConfig
