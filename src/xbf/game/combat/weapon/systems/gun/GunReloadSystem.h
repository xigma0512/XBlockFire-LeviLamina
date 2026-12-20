#pragma once

namespace xbf::game {

// systems/gun/GunReloadSystem.ts: reload driven by the player:state.reload animation-controller state machine
// (sneak + attack), plus the drop key (Q) when WeaponSettings dropKeyReload is on.
namespace GunReloadSystem {
void init();
void shutdown();
} // namespace GunReloadSystem

} // namespace xbf::game
