#pragma once

namespace xbf::game {

// systems/gun/GunReloadSystem.ts: reload driven by the player:state.reload animation-controller state machine.
namespace GunReloadSystem {
void init();
void shutdown();
} // namespace GunReloadSystem

} // namespace xbf::game
