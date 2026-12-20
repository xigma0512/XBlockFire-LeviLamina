#pragma once

#include "xbf/api/Items.h"

namespace xbf::game {

// utils/ItemStackFactory.ts: ItemStackFactory::create(info) == xbf::makeItem(ItemSpec).
// (canDestroy / canPlaceOn are not used by any caller and not supported.)
using ItemStackInfo = xbf::ItemSpec;

namespace ItemStackFactory {
inline ItemStack create(ItemStackInfo const& info) { return xbf::makeItem(info); }
} // namespace ItemStackFactory

} // namespace xbf::game
