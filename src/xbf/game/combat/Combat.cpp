#include "xbf/game/combat/Combat.h"

#include "xbf/game/combat/weapon/actors/item/GunActors.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/bullet/AimSync.h"
#include "xbf/game/combat/weapon/systems/bullet/LagCalibration.h"
#include "xbf/game/combat/weapon/systems/bullet/LagCompensation.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/combat/weapon/systems/gun/GunFireSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/combat/weapon/systems/gun/GunWeight.h"
#include "xbf/game/combat/weapon/systems/gun/ScopeSystem.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"
#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/ui/hotbar/Hotbar.h"

namespace xbf::game::Combat {

void init() {
    WeaponSettings::load();
    ActorManager::init();

    // Hotbar.ts seams: clone actors when the hotbar is re-created, default Glock17 sidearm for slot 1.
    hotbarWeaponHooks().resetActorItem = [](ItemStack const& item) -> std::optional<ItemStack> {
        auto actor = ActorManager::getActor(item);
        if (!actor) return std::nullopt;

        auto clone = actor->clone();
        ActorManager::removeActor(actor->uuid);
        return clone->item;
    };
    hotbarWeaponHooks().createSpawnSidearm = [] { return createGunActor<Glock17>()->item; };
    // Drop key reload: a locked item is never dropped by the client, so guns go out unlocked.
    hotbarWeaponHooks().prepareItem = [](ItemStack& item) {
        auto actor = ActorManager::getActor(item);
        if (actor && actor->hasComponent(ComponentId::Gun)) setLockMode(item, ItemLockMode::None);
    };

    GrenadeBounce::init();
    GrenadeSystem::init();
    FlashGlow::init();
    LagCompensation::init();
    LagCalibration::init();
    AimSync::init();
    GunFireSystem::init();
    FirePrediction::init();
    GunRaiseSystem::init();
    GunReloadSystem::init();
    ScopeSystem::init();
    GunWeight::init();
    GunSlotGuard::init();
    ItemRaise::init();
    KnifeSystem::init();
}

void shutdown() {
    KnifeSystem::shutdown();
    ItemRaise::shutdown();
    GunSlotGuard::shutdown();
    GunWeight::shutdown();
    ScopeSystem::shutdown();
    GunReloadSystem::shutdown();
    GunRaiseSystem::shutdown();
    FirePrediction::shutdown();
    GunFireSystem::shutdown();
    AimSync::shutdown();
    LagCalibration::shutdown();
    LagCompensation::shutdown();
    FlashGlow::shutdown();
    GrenadeSystem::shutdown();
    GrenadeBounce::shutdown();
    hotbarWeaponHooks() = {};
    ActorManager::shutdown();
}

} // namespace xbf::game::Combat
