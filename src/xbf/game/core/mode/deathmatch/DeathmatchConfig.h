#pragma once

#include "xbf/game/ui/form/shop/ShopTypes.h"

namespace xbf::game::DeathmatchConfig {

// Times in ticks.
inline constexpr int         IDLE_TIME                  = 20 * 20;
inline constexpr int         PRE_START_TIME             = 10 * 20;
inline constexpr int         SHOP_TIME                  = 10 * 20; // after the start and after every respawn
inline constexpr int         ACTION_TIME                = 10 * 60 * 20;
inline constexpr int         WINNING_SCORE              = 50;
inline constexpr int         RESPAWN_DELAY              = 5 * 20;
inline constexpr int         THROWABLE_RESTOCK_INTERVAL = 30 * 20;
inline constexpr int         GAMEOVER_TIME              = 10 * 20;
inline constexpr const char* MELEE_ITEM_ID              = "xblockfire:knife";
inline constexpr ArmorTier   ARMOR_TIER                 = ArmorTier::Light;

} // namespace xbf::game::DeathmatchConfig
