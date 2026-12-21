#pragma once

namespace xbf::game::BombPlantConfig {

// modules/core/gamemodes/BombPlant/BombPlantConfig.ts (ticks)
inline constexpr int IDLE_TIME       = 20 * 20;
inline constexpr int BUYING_TIME     = 10 * 20;
inline constexpr int ACTION_TIME     = 120 * 20;
inline constexpr int C4_PLANTED_TIME = 50 * 20;
inline constexpr int ROUND_END_TIME  = 10 * 20;
inline constexpr int GAMEOVER_TIME   = 10 * 20;
inline constexpr int WINNING_SCORE   = 5;
// Sides are swapped once after this many rounds; at WINNING_SCORE-1 all (4:4) the last round's sides are random.
inline constexpr int SWITCH_SIDE_ROUNDS = WINNING_SCORE - 1;

} // namespace xbf::game::BombPlantConfig
