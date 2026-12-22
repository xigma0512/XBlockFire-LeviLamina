#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/weapon/systems/gun/GunFireSystem.h"

#include "xbf/api/Events.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunFireComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunMagazineComponent.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/AimSync.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <memory>

namespace xbf::game::GunFireSystem {

namespace {
Subs gSubs;

void emitGunFired(Player& player, FireModeEnum fireMode, int fireRate) {
    gameEvents::gunFired().emit(GunFiredEvent{idOf(player), fireMode, (double)fireRate});
}

bool holdsGun(Player& player, ItemActor const& gun) {
    auto const* handItem = getPlayerHandItem(player);
    auto        actor    = handItem ? ActorManager::getActor(*handItem) : nullptr;
    return actor && actor->uuid == gun.uuid;
}

void workBoltLater(PlayerId id, std::shared_ptr<ItemActor> const& actor) {
    preciseClock::scheduler().runTimeout(
        [id, actor] {
            auto* player = findPlayer(id);
            if (!player || !player->isAlive() || !holdsGun(*player, *actor) || !GunRaiseSystem::isRaised(*player)) return;
            if (prop::nativeString(*player, prop::kStateReload) == GunReloadState::Reloading) return;
            GunAnimations::playGunBoltAnimation(*player, *actor);
        },
        preciseClock::steps(GunAnimations::BOLT_DELAY_MS)
    );
}

bool fire(Player& player, std::shared_ptr<ItemActor> const& gunActor, bool firstOfPress) {
    auto* magazineComp = gunActor->getComponent<GunMagazineComponent>();
    if (!magazineComp) return false;

    // PORT-FIX (latency): the original deferred the feedback below with system.run because Script API before-events
    // are read-only. Native listeners may act at once, so everything runs in the same tick as the trigger.
    if (magazineComp->ammo <= 0) {
        Sound::playTo("xblockfire.empty_gun", player);
        return false;
    }

    magazineComp->ammo--;
    auto* gunFireComp = gunActor->getComponent<GunFireComponent>();
    AimSync::aim(player, firstOfPress, [gunActor, shot = BulletSystem::prepare(player, *gunActor)](Player& shooter, Vec3 const& view, double waitedMs) mutable {
        shot.view     = view;
        shot.waitedMs = waitedMs;
        for (int i = 0; i < gunActor->getComponent<GunFireComponent>()->bullet_spread; ++i) BulletSystem::shoot(shooter, gunActor, shot);
    });

    GunAnimations::playGunFireAnimation(player, *gunActor, firstOfPress);
    if (gunFireComp->worked_by_hand) workBoltLater(idOf(player), gunActor);
    return true;
}

void startFireCooldownFor(PlayerId id, int fireRate) {
    TaskId cooldownTaskId = preciseClock::scheduler().runTimeout(
        [id] { gunRuntimeState().clearFireCooldown(id); }, preciseClock::steps(fireRate)
    );
    gunRuntimeState().startFireCooldown(id, cooldownTaskId);
}

void fullAutoFire(Player& player, std::shared_ptr<ItemActor> const& actor) {
    PlayerId id = idOf(player);
    if (!GunRaiseSystem::isRaised(player)) return;
    if (gunRuntimeState().hasFullAutoTask(id)) return;
    if (gunRuntimeState().isFireCoolingDown(id)) return;

    auto* gunFireComp = actor->getComponent<GunFireComponent>();
    int   fireRate    = gunFireComp->fire_rate;

    fire(player, actor, true);
    auto  taskIdHolder = std::make_shared<TaskId>(kNoTask);
    *taskIdHolder      = preciseClock::scheduler().runInterval(
        [id, actor, taskIdHolder] {
            if (!gunRuntimeState().isFullAutoTask(id, *taskIdHolder)) return;
            auto* p = findPlayer(id);
            // The slot change event comes with the next level tick: do not fire the old gun until then.
            if (!p || !holdsGun(*p, *actor)) {
                gunRuntimeState().stopFiring(id);
                return;
            }
            fire(*p, actor, false);
        },
        preciseClock::steps(fireRate)
    );

    startFireCooldownFor(id, fireRate);
    gunRuntimeState().setFullAutoTask(id, *taskIdHolder);
}

void burstFire(Player& player, std::shared_ptr<ItemActor> const& actor) {
    PlayerId id = idOf(player);
    if (!GunRaiseSystem::isRaised(player)) return;
    if (gunRuntimeState().hasFullAutoTask(id)) return;
    if (gunRuntimeState().isFireCoolingDown(id)) return;

    auto* gunFireComp = actor->getComponent<GunFireComponent>();
    startFireCooldownFor(id, gunFireComp->fire_rate);
    if (!fire(player, actor, true)) return;
    emitGunFired(player, gunFireComp->fire_mode, gunFireComp->fire_rate);

    auto left = std::make_shared<int>(gunFireComp->burst_count - 1);
    if (*left <= 0) return;
    TaskId taskId = preciseClock::scheduler().runInterval(
        [id, actor, left] {
            auto* p  = findPlayer(id);
            bool  go = p && prop::nativeBool(*p, prop::kCanUseItem).value_or(false) && holdsGun(*p, *actor)
                    && fire(*p, actor, false);
            if (!go || --*left <= 0) gunRuntimeState().stopFiring(id);
        },
        preciseClock::steps(gunFireComp->burst_interval)
    );
    gunRuntimeState().setFullAutoTask(id, taskId, true);
}

void semiAutoFire(Player& player, std::shared_ptr<ItemActor> const& actor) {
    PlayerId id          = idOf(player);
    auto*    gunFireComp = actor->getComponent<GunFireComponent>();
    int      fireRate    = gunFireComp->fire_rate;

    if (gunFireComp->release_to_fire) {
        gunRuntimeState().setPendingReleaseFire(id, PendingReleaseFire{actor, gunFireComp->fire_mode, fireRate});
        return;
    }

    if (!GunRaiseSystem::isRaised(player)) return;
    if (gunRuntimeState().isFireCoolingDown(id)) return;

    if (fire(player, actor, true)) emitGunFired(player, gunFireComp->fire_mode, fireRate);
    startFireCooldownFor(id, fireRate);
}
} // namespace

void init() {
    // fullAutoFireTrigger: world.beforeEvents.itemUse
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        Player& player = ev.player;
        if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return;

        auto const* handItem = getPlayerHandItem(player);
        if (!handItem) return;
        auto actor = ActorManager::getActor(*handItem);
        if (!actor) return;
        if (!actor->hasComponent(ComponentId::Gun)) return;

        auto* gunFireComp = actor->getComponent<GunFireComponent>();
        bool  isReloading = prop::nativeString(player, prop::kStateReload) == GunReloadState::Reloading;
        bool  releaseToFire = gunFireComp->release_to_fire;
        if (isReloading && !releaseToFire) return;

        startFiring(player, actor);
    });

    // semiAutoFireTrigger: world.afterEvents.itemReleaseUse (emitted before itemStopUse)
    gSubs.add(events::itemReleaseUse(), [](Player& player, ItemStack const&, int) {
        PlayerId id      = idOf(player);
        auto     pending = gunRuntimeState().consumePendingReleaseFire(id);
        if (!pending) return;
        if (prop::nativeString(player, prop::kStateReload) == GunReloadState::Reloading) return;
        if (!GunRaiseSystem::isRaised(player)) return;
        if (gunRuntimeState().isFireCoolingDown(id)) return;

        if (fireFromRelease(player, pending->actor)) emitGunFiredFromRelease(player, pending->fireMode, pending->fireRate);

        startFireCooldownFor(id, pending->fireRate);
    });

    // stopFireTrigger: world.afterEvents.itemStopUse
    gSubs.add(events::itemStopUse(), [](Player& player, ItemStack const&, int) {
        PlayerId id = idOf(player);
        gunRuntimeState().clearPendingReleaseFire(id);
        gunRuntimeState().releaseTrigger(id);
    });

    // cleanupTrigger: world.afterEvents.playerLeave (only the id is used)
    gSubs.add(events::playerLeave(), [](Player& player) {
        PlayerId id = idOf(player);
        preciseClock::scheduler().run([id] { gunRuntimeState().cleanupPlayer(id); });
    });
}

void shutdown() {
    gSubs.clear();
    gunRuntimeState().clear();
}

void startFiring(Player& player, std::shared_ptr<ItemActor> const& gunActor) {
    auto* gunFireComp = gunActor->getComponent<GunFireComponent>();
    if (!gunFireComp) return;

    switch (gunFireComp->fire_mode) {
    case FireModeEnum::FullyAuto: fullAutoFire(player, gunActor); break;
    case FireModeEnum::SemiAuto: semiAutoFire(player, gunActor); break;
    case FireModeEnum::Burst: burstFire(player, gunActor); break;
    }
}

bool fireFromRelease(Player& player, std::shared_ptr<ItemActor> const& actor) { return fire(player, actor, true); }

void emitGunFiredFromRelease(Player& player, FireModeEnum fireMode, int fireRate) { emitGunFired(player, fireMode, fireRate); }

} // namespace xbf::game::GunFireSystem
