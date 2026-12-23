#include "xbf/game/combat/weapon/systems/gun/GunFireSystem.h"

#include "xbf/api/Events.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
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

#include "mc/world/actor/player/Player.h"

#include <memory>

namespace xbf::game::GunFireSystem {

namespace {
Subs gSubs;

void emitGunFired(Player& player, GunActor const& gun) {
    gameEvents::gunFired().emit(GunFiredEvent{idOf(player), gun.config.fire.mode, (double)gun.config.fire.rate});
}

bool holdsGun(Player& player, GunActor const& gun) {
    auto const* handItem = getPlayerHandItem(player);
    return handItem && ActorManager::getActor(*handItem).get() == &gun;
}

bool isReloading(Player& player) { return prop::nativeString(player, prop::kStateReload) == GunReloadState::Reloading; }

void workBoltLater(PlayerId id, std::shared_ptr<GunActor> const& actor) {
    preciseClock::scheduler().runTimeout(
        [id, actor] {
            auto* player = findPlayer(id);
            if (!player || !player->isAlive() || !holdsGun(*player, *actor) || !GunRaiseSystem::isRaised(*player)) return;
            if (isReloading(*player)) return;
            GunAnimations::playGunBoltAnimation(*player, *actor);
        },
        preciseClock::steps(GunAnimations::BOLT_DELAY_MS)
    );
}

bool fire(Player& player, std::shared_ptr<GunActor> const& gunActor, bool firstOfPress) {
    if (gunActor->ammo <= 0) {
        Sound::playTo("xblockfire.empty_gun", player);
        return false;
    }

    gunActor->ammo--;
    AimSync::aim(player, firstOfPress, [gunActor, shot = BulletSystem::prepare(player, *gunActor)](Player& shooter, Vec3 const& view, double waitedMs) mutable {
        shot.view     = view;
        shot.waitedMs = waitedMs;
        for (int i = 0; i < gunActor->config.fire.bulletSpread; ++i) BulletSystem::shoot(shooter, *gunActor, shot);
    });

    GunAnimations::playGunFireAnimation(player, *gunActor, firstOfPress);
    if (gunActor->config.fire.workedByHand) workBoltLater(idOf(player), gunActor);
    return true;
}

void startFireCooldownFor(PlayerId id, int fireRate) {
    gunRuntimeState().startFireCooldown(id, preciseClock::steps(fireRate));
}

bool canFire(Player& player) { return GunRaiseSystem::isRaised(player) && !gunRuntimeState().isFireCoolingDown(idOf(player)); }

void fullAutoFire(Player& player, std::shared_ptr<GunActor> const& actor) {
    PlayerId id       = idOf(player);
    int      fireRate = actor->config.fire.rate;
    if (!GunRaiseSystem::isRaised(player) || gunRuntimeState().hasFullAutoTask(id)) return;

    auto shoot = [id, actor, fireRate] {
        auto* p = findPlayer(id);
        // The slot change event comes with the next level tick: do not fire the old gun until then.
        if (!p || !holdsGun(*p, *actor)) {
            gunRuntimeState().stopFiring(id);
            return false;
        }
        startFireCooldownFor(id, fireRate); // each shot: a new press must not come sooner either
        fire(*p, actor, false);
        return true;
    };
    auto keepFiring = [id, shoot, fireRate] {
        gunRuntimeState().setFullAutoTask(
            id,
            preciseClock::scheduler().runInterval([shoot] { shoot(); }, preciseClock::steps(fireRate))
        );
    };

    // Pressed again right after a shot: the trigger is held, so fire as soon as the gun is ready.
    if (int left = gunRuntimeState().fireCooldownLeft(id); left > 0) {
        gunRuntimeState().setFullAutoTask(id, preciseClock::scheduler().runTimeout([shoot, keepFiring] {
            if (shoot()) keepFiring();
        }, left));
        return;
    }
    startFireCooldownFor(id, fireRate);
    fire(player, actor, true);
    keepFiring();
}

void burstFire(Player& player, std::shared_ptr<GunActor> const& actor) {
    PlayerId    id     = idOf(player);
    auto const& config = actor->config.fire;
    if (!canFire(player) || gunRuntimeState().hasFullAutoTask(id)) return;

    startFireCooldownFor(id, config.rate);
    if (!fire(player, actor, true)) return;
    emitGunFired(player, *actor);

    auto left = std::make_shared<int>(config.burstCount - 1);
    if (*left <= 0) return;
    TaskId taskId = preciseClock::scheduler().runInterval(
        [id, actor, left] {
            auto* p  = findPlayer(id);
            bool  go = p && prop::nativeBool(*p, prop::kCanUseItem).value_or(false) && holdsGun(*p, *actor)
                    && fire(*p, actor, false);
            if (!go || --*left <= 0) gunRuntimeState().stopFiring(id);
        },
        preciseClock::steps(config.burstInterval)
    );
    gunRuntimeState().setFullAutoTask(id, taskId, true);
}

void singleFire(Player& player, std::shared_ptr<GunActor> const& actor) {
    if (!canFire(player)) return;
    if (fire(player, actor, true)) emitGunFired(player, *actor);
    startFireCooldownFor(idOf(player), actor->config.fire.rate);
}

void pullTrigger(Player& player, std::shared_ptr<GunActor> const& actor) {
    switch (actor->config.fire.mode) {
    case FireModeEnum::FullyAuto: fullAutoFire(player, actor); break;
    case FireModeEnum::Burst: burstFire(player, actor); break;
    case FireModeEnum::SemiAuto:
        if (actor->config.fire.releaseToFire) gunRuntimeState().setPendingReleaseFire(idOf(player), actor);
        else singleFire(player, actor);
        break;
    }
}
} // namespace

void init() {
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        Player& player = ev.player;
        if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return;

        auto const* handItem = getPlayerHandItem(player);
        auto        actor    = handItem ? ActorManager::getActor(*handItem) : nullptr;
        if (!actor) return;
        if (isReloading(player) && !actor->config.fire.releaseToFire) return;

        pullTrigger(player, actor);
    });

    // emitted before itemStopUse
    gSubs.add(events::itemReleaseUse(), [](Player& player, ItemStack const&, int) {
        auto actor = gunRuntimeState().consumePendingReleaseFire(idOf(player));
        if (!actor || !holdsGun(player, *actor)) return; // killed or re-equipped with the scope open
        if (!isReloading(player)) singleFire(player, actor);
    });

    gSubs.add(events::itemStopUse(), [](Player& player, ItemStack const&, int) {
        PlayerId id = idOf(player);
        gunRuntimeState().clearPendingReleaseFire(id);
        gunRuntimeState().releaseTrigger(id);
    });

    gSubs.add(events::playerLeave(), [](Player& player) {
        PlayerId id = idOf(player);
        preciseClock::scheduler().run([id] { gunRuntimeState().cleanupPlayer(id); });
    });
}

void shutdown() {
    gSubs.clear();
    gunRuntimeState().clear();
}

} // namespace xbf::game::GunFireSystem
