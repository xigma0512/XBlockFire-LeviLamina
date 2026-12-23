#pragma once

class Player;

namespace xbf::game {

// Movement speed = weight of the item in hand, updated on hotbar slot change.
namespace GunWeight {
void init();
void shutdown();
// The hotbar has been replaced (HotbarManager::sendHotbar).
void update(Player& player);
} // namespace GunWeight

} // namespace xbf::game
