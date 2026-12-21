#pragma once

#include "xbf/api/Server.h"

#include <functional>

namespace xbf::game {

// ui/form/shop/DeathmatchShop.ts
namespace DeathmatchShop {

// `canOpen` is re-evaluated on every (re)open and every click; an empty function means "always".
void open(
    Player&               player,
    bool                  playOpenSound = true,
    std::function<bool()> canOpen       = {}
);

} // namespace DeathmatchShop

} // namespace xbf::game
