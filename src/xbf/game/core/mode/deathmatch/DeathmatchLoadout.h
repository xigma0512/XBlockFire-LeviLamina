#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

namespace DeathmatchLoadout {

void apply(Player& player);
void restockThrowables(Player& player);
void clearShopItem(Player& player);

} // namespace DeathmatchLoadout

} // namespace xbf::game
