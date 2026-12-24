#pragma once

class Player;

namespace xbf::game {

// Movement speed = weight of the item in hand, checked every tick.
namespace GunWeight {
void init();
void shutdown();
// At once, after the hotbar has been replaced (HotbarManager::sendHotbar).
void update(Player& player);
} // namespace GunWeight

} // namespace xbf::game
