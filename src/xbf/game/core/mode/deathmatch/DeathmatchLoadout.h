#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// modules/core/gamemodes/Deathmatch/DeathmatchLoadout.ts
namespace DeathmatchLoadout {

void apply(Player& player);
void applyMeleeItem(Player& player);
void restockThrowables(Player& player);
void applyShopItem(Player& player);
void clearShopItem(Player& player);
void applyTeamArmor(Player& player);

} // namespace DeathmatchLoadout

} // namespace xbf::game
