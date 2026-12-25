#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

namespace DeathmatchShop {

// DeathmatchShopRules are asked again on every (re)open and every click.
void open(Player& player, bool playOpenSound = true);

} // namespace DeathmatchShop

} // namespace xbf::game
