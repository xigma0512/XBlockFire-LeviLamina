#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

namespace DeathmatchShop {

// `canOpen` is asked again on every (re)open and every click.
void open(Player& player, bool playOpenSound, bool (*canOpen)(Player&));

} // namespace DeathmatchShop

} // namespace xbf::game
