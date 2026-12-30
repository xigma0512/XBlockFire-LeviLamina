#pragma once

#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace xbf::game {

// Keys: the gun ids of ShopCatalog.cpp.
GunConfigType const& gunConfig(std::string const& id);

// The guns by their number: xblockfire:gun_index of a gun on the ground and player:raise_seq. Same order as ORDER in
// tools/rp/gen_dropped_gun.py, which the other tools use too (scripts/check.py compares them).
inline constexpr std::array<std::string_view, 14> kGunOrder{
    "glock17", "deagle", "ak47", "m4a4", "awp", "p90", "sg200",
    "ump45", "skorpion", "mdr", "m249", "ssg08", "sawed_off", "usp_s",
};
// 1 to 14, in that order; 0: no gun
constexpr int gunNumber(std::string_view id) {
    auto found = std::ranges::find(kGunOrder, id);
    return found == kGunOrder.end() ? 0 : (int)(found - kGunOrder.begin()) + 1;
}

} // namespace xbf::game
