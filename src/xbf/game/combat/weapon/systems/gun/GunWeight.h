#pragma once

namespace xbf::game {

// Movement speed = weight of the item in hand, updated on hotbar slot change and whenever
// the hotbar is replaced (shop, pickup, debug weapons).
namespace GunWeight {
void init();
void shutdown();
} // namespace GunWeight

} // namespace xbf::game
