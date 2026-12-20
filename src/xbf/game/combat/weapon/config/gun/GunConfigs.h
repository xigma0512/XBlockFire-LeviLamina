#pragma once

#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

#include <string>

namespace xbf::game {

// config/gun/GunConfigs.ts `GUN_CONFIGS`: keys glock17, deagle, ak47, m4a4, awp, p90, sg200.
GunConfigType const& gunConfig(std::string const& id);

} // namespace xbf::game
