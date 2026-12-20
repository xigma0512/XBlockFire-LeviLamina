#pragma once

#include "xbf/api/Server.h"

class ItemStack;

namespace xbf::game {

// utils/others/Entity.ts getPlayerHandItem: item in the main hand, nullptr when the hand is empty.
ItemStack const* getPlayerHandItem(Player& player);

} // namespace xbf::game
