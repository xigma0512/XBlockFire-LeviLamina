#pragma once

#include "xbf/game/core/shop/ShopTypes.h"
#include "xbf/game/settings/MatchSettings.h"

namespace xbf::game::DeathmatchConfig {

// Times in ticks.
inline constexpr int         PRE_START_TIME = 10 * 20;
inline constexpr int         SHOP_TIME      = 10 * 20; // after the start and after every respawn
inline constexpr int         GAMEOVER_TIME  = 10 * 20;
inline constexpr ArmorTier   ARMOR_TIER     = ArmorTier::Light;

// By what an admin can set (match.json), as it was when the match of the room began (Room::rules()).
inline int matchTime(MatchSettings::DeathmatchRules const& rules) { return rules.matchSeconds * 20; }
inline int respawnDelay(MatchSettings::DeathmatchRules const& rules) { return rules.respawnSeconds * 20; }

} // namespace xbf::game::DeathmatchConfig
