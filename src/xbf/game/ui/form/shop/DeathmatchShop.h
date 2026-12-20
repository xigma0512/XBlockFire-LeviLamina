#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"

#include <functional>

namespace xbf::game {

// ui/form/shop/DeathmatchShop.ts
namespace DeathmatchShop {

// tabId: Primary or Secondary. `canOpen` is re-evaluated on every (re)open; an empty function means "always".
void open(
    Player&               player,
    ShopCategoryId        tabId         = ShopCategoryId::Primary,
    bool                  playOpenSound = true,
    std::function<bool()> canOpen       = {}
);

} // namespace DeathmatchShop

} // namespace xbf::game
