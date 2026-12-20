#pragma once

#include "xbf/game/ui/form/shop/ShopTypes.h"

namespace xbf::game::DeathmatchConfig {

// modules/core/gamemodes/Deathmatch/DeathmatchConfig.ts (ticks)
inline constexpr int         ACTION_TIME                = 10 * 60 * 20;
inline constexpr int         WINNING_SCORE              = 50;
inline constexpr int         RESPAWN_DELAY              = 5 * 20;
inline constexpr int         THROWABLE_RESTOCK_INTERVAL = 30 * 20;
inline constexpr int         GAMEOVER_TIME              = 10 * 20;
inline constexpr const char* SHOP_ITEM_ID               = "minecraft:feather";
inline constexpr const char* MELEE_ITEM_ID              = "minecraft:netherite_sword";
inline constexpr int         SHOP_POINT_LIMIT           = 99999;
inline constexpr ArmorTier   ARMOR_TIER                 = ArmorTier::Light;

} // namespace xbf::game::DeathmatchConfig
