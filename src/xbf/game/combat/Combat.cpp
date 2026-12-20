#include "xbf/game/combat/Combat.h"

#include "xbf/game/combat/weapon/actors/item/GunActors.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/combat/weapon/systems/gun/GunFireSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunWeight.h"
#include "xbf/game/ui/hotbar/Hotbar.h"

namespace xbf::game::Combat {

void init() {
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

    BulletSystem::init();
    GrenadeBounce::init();
    GrenadeSystem::init();
    GunFireSystem::init();
    FirePrediction::init();
    GunRaiseSystem::init();
    GunReloadSystem::init();
    GunWeight::init();
}

void shutdown() {
    GunWeight::shutdown();
    GunReloadSystem::shutdown();
    GunRaiseSystem::shutdown();
    FirePrediction::shutdown();
    GunFireSystem::shutdown();
    GrenadeSystem::shutdown();
    GrenadeBounce::shutdown();
    BulletSystem::shutdown();
    hotbarWeaponHooks() = {};
    ActorManager::shutdown();
}

} // namespace xbf::game::Combat
