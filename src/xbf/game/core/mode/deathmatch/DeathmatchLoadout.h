#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"
#include "xbf/game/ui/hotbar/Hotbar.h"

namespace xbf::game {

namespace DeathmatchLoadout {

void apply(Player& player);
bool hasThrowable(Player& player, ShopProduct const& product);
void giveThrowable(Player& player, ShopProduct const& product);
// The throwables the player had in `before`: a new gun rebuilds the hotbar without them.
void returnThrowables(Player& player, IHotbar const& before);
void clearShopItem(Player& player);

} // namespace DeathmatchLoadout

} // namespace xbf::game
