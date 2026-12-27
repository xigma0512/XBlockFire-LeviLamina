#pragma once

#include "xbf/game/core/shop/ShopTypes.h"
#include "xbf/game/settings/MatchSettings.h"

namespace xbf::game::DeathmatchConfig {

// Times in ticks.
inline constexpr int         PRE_START_TIME = 10 * 20;
inline constexpr int         SHOP_TIME      = 10 * 20; // after the start and after every respawn
inline constexpr int         GAMEOVER_TIME  = 10 * 20;
inline constexpr ArmorTier   ARMOR_TIER     = ArmorTier::Light;

// What an admin can set (match.json), as it was when the match began.
inline MatchSettings::DeathmatchRules const& rules() { return MatchSettings::ofMatch().deathmatch; }

inline int matchTime() { return rules().matchSeconds * 20; }
inline int respawnDelay() { return rules().respawnSeconds * 20; }

} // namespace xbf::game::DeathmatchConfig
