#pragma once

#include "xbf/game/core/LoadoutManager.h"

namespace xbf::game {

// modules/core/gamemodes/BombPlant/EconomyManager.ts. The mutating functions return a LoadoutError (lang key,
// e.g. "shop.error.no_points") instead of throwing; nullopt = success.
namespace EconomyManager {

int  getUsedPoints(Player& player);
bool canAffordProduct(Player& player, ShopProduct const& product, int pointLimit);

LoadoutError setPrimary(Player& player, std::string const& productId, int pointLimit);
LoadoutError setSecondary(Player& player, std::string const& productId, int pointLimit);
LoadoutError setArmor(Player& player, ArmorTier armorTier, int pointLimit);
LoadoutError addThrowable(Player& player, std::string const& productId, int pointLimit);

// Returns true when the loadout had to be reset because it exceeded the limit.
bool sanitizeForCurrentRound(Player& player, int pointLimit);

} // namespace EconomyManager

} // namespace xbf::game
