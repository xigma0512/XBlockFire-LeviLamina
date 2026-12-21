#pragma once

namespace xbf::game {

// Reload on the drop key (Q): Player::drop of a gun is cancelled and starts a reload (the original Script API version
// used sneak + attack). player:state.reload carries the state; the behavior pack fails it on weapon switch / death.
namespace GunReloadSystem {
void init();
void shutdown();

// Reloading does not use up spare ammo: deathmatch, and outside a match (debug weapons).
bool hasInfiniteSpareAmmo();
} // namespace GunReloadSystem

} // namespace xbf::game
