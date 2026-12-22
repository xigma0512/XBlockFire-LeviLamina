#pragma once

#include "xbf/api/Items.h"

namespace xbf::game {

// ItemStackFactory::create(info) == xbf::makeItem(ItemSpec).
using ItemStackInfo = xbf::ItemSpec;

namespace ItemStackFactory {
inline ItemStack create(ItemStackInfo const& info) { return xbf::makeItem(info); }
} // namespace ItemStackFactory

} // namespace xbf::game
