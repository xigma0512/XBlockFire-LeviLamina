#pragma once

namespace xbf::game::Combat {

// All weapon systems, ActorManager and the hotbar weapon hooks. InvincibilitySystem::init() is called separately by
// Game.cpp.
void init();
void shutdown();

} // namespace xbf::game::Combat
