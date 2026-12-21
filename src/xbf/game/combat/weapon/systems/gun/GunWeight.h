#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// systems/gun/GunWeight.ts: movement speed = weight of the item in hand, updated on hotbar slot change and whenever
// the hotbar is replaced (shop, pickup, debug weapons).
namespace GunWeight {
void init();
void shutdown();
void refresh(Player& player);
} // namespace GunWeight

} // namespace xbf::game
