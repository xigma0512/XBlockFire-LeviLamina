#include "xbf/game/Game.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/Performance.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/WorldSetup.h"

namespace xbf::game {

// Initialization order mirrors the original import order (main.ts): combat -> core -> player -> world ->
// command -> ui. Later stages add their module init() calls at the marked places.
void init() {
    // ---- base services (imported first by combat/InvincibilitySystem) ----
    HudDriver::init();
    Performance::init();

    // ---- modules/combat ----
    InvincibilitySystem::init();
    // [stage 2+] weapon systems: BulletSystem, GrenadeBounce, GrenadeSystem, GunFireSystem, GunRaiseSystem,
    //            GunReloadSystem, GunWeight (also fill hotbarWeaponHooks())

    // ---- modules/core ----
    // [stage 5] GameModeRegistry::registerMode(...) for BombPlant / Deathmatch must happen here, before the first
    //           gameroom() call (first PhaseManager tick).
    PhaseManager::init();

    // ---- modules/player ----
    // [later stage] PlayerDeathHandler::init()
    MemberManager::init();

    // ---- modules/world ----
    WorldSetup::init();

    // ---- command / ui ----
    // [later stages] CommandRegistry, shops, lobby menu listener, GunFireCooldownView, WeaponView
}

void shutdown() {
    WorldSetup::shutdown();
    MemberManager::shutdown();
    PhaseManager::shutdown();
    resetGameRoom();
    GameModeRegistry::clear();
    InvincibilitySystem::shutdown();
    Performance::shutdown();
    HudDriver::shutdown();
    UiStateManager::clearState();
    resetVariables();
    scheduler().clearAll();
}

} // namespace xbf::game
