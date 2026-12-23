#pragma once

#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

#include <string>

namespace xbf::game {

// Keys: the gun ids of ShopCatalog.cpp.
GunConfigType const& gunConfig(std::string const& id);

} // namespace xbf::game
