#pragma once

#include <string>

class Player;

namespace xbf::game {

// Reload on the drop key (Q): Player::drop of a gun is cancelled and starts a reload.
// player:state.reload carries the state; the behavior pack fails it on weapon switch / death.
namespace GunReloadSystem {
void init();
void shutdown();

// Ends the reload that is running; false when there is none.
bool cancel(Player& player);

// The bar that the player sees above the hotbar while reloading; empty when none is running.
[[nodiscard]] std::string progress(Player const& player);
} // namespace GunReloadSystem

} // namespace xbf::game
