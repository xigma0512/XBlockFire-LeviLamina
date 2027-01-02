#pragma once

#include "xbf/game/settings/MatchSettings.h"

#include <algorithm>

namespace xbf::game::BombPlantConfig {

// Times in ticks.
// The shop stays open this long after the buying phase, until the player moves further than the range (blocks; teammates
// push each other a little) or uses an item. See LateShop.h.
inline constexpr int    LATE_SHOP_TIME  = 20 * 20;
inline constexpr double LATE_SHOP_RANGE = 1.0;
inline constexpr int    ROUND_END_TIME  = 6 * 20;
inline constexpr int    GAMEOVER_TIME   = 10 * 20;

// By what an admin can set (match.json), as it was when the match of the room began (Room::rules()).
inline int firstBuyingTime(MatchSettings::BombPlantRules const& rules) { return rules.firstBuyingSeconds * 20; }
inline int buyingTime(MatchSettings::BombPlantRules const& rules) { return rules.buyingSeconds * 20; }
inline int roundTime(MatchSettings::BombPlantRules const& rules) { return rules.roundSeconds * 20; }
inline int c4Time(MatchSettings::BombPlantRules const& rules) { return rules.c4Seconds * 20; }
// "Sides switched", from the start of the buying phase: gone before the shortest one ends.
inline int newsTime(MatchSettings::BombPlantRules const& rules) { return std::min({6 * 20, firstBuyingTime(rules) - 20, buyingTime(rules) - 20}); }

} // namespace xbf::game::BombPlantConfig
