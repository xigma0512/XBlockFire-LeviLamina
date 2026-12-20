#pragma once

namespace xbf::game::Combat {

// modules/combat/index.ts: side-effect imports (InvincibilitySystem, BulletSystem, GrenadeBounce, GrenadeSystem,
// GunFireSystem, GunRaiseSystem, GunReloadSystem, GunWeight) plus ActorManager and the hotbar weapon hooks.
// InvincibilitySystem::init() is called separately by Game.cpp (stage 1).
void init();
void shutdown();

} // namespace xbf::game::Combat
