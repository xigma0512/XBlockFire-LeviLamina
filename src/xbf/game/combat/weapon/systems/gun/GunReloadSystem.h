#pragma once

class Player;

namespace xbf::game {

// Reload on the drop key (Q): Player::drop of a gun is cancelled and starts a reload.
// player:state.reload carries the state; the behavior pack fails it on weapon switch / death.
namespace GunReloadSystem {
void init();
void shutdown();

// Ends the reload that is running; false when there is none.
bool cancel(Player& player);

// Reloading does not use up spare ammo: deathmatch, and outside a match (debug weapons).
bool hasInfiniteSpareAmmo();
} // namespace GunReloadSystem

} // namespace xbf::game
