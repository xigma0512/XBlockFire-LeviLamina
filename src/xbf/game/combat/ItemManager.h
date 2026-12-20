#pragma once

#include "xbf/api/Items.h"
#include "xbf/game/settings/Config.h"

#include <optional>

namespace xbf::game {

// modules/combat/ItemManager.ts (`UnCommonItems`): armor ItemStacks stored in a world chest.
namespace UnCommonItems {

// Copy of the item in the configured chest slot with lockMode = slot.
// The original throws ("Cannot found UnCommonItems container." / "<type> item is undefined");
// PORT-FIX: the error is logged and nullopt returned instead.
std::optional<ItemStack> getItem(Config::uncommon_items::Item type);

} // namespace UnCommonItems

} // namespace xbf::game
