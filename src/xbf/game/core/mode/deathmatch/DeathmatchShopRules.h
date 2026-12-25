#pragma once

#include "xbf/game/core/LoadoutManager.h"

// What the deathmatch shop allows. The form (ui/form/shop/DeathmatchShop) only shows it.
namespace xbf::game::DeathmatchShopRules {

// Lang key of why the player cannot choose guns now, nullptr when they can. Also for a form that is still open: it does
// not work in the shop time of another mode.
char const* closedReason(Player& player);

// Free of charge.
LoadoutError choose(Player& player, ShopProduct const& product);

} // namespace xbf::game::DeathmatchShopRules
