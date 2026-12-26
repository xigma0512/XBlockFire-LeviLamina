#include "xbf/game/combat/weapon/systems/gun/GunFireSystem.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/FiringLog.h"
#include "xbf/game/combat/weapon/systems/bullet/AimSync.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/combat/weapon/systems/gun/ViewKick.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <memory>
#include <optional>

namespace xbf::game::GunFireSystem {

namespace {
Subs gSubs;

// Not for full auto: there the next shot follows by itself.
void emitCooldown(Player& player, GunActor const& gun) {
    double rate = gun.config.fire.rate;
    gameEvents::itemWait().emit({player, ItemWaitEvent::Kind::Cooldown, rate, rate});
}

bool holdsGun(Player& player, GunActor const& gun) {
    auto const* handItem = getPlayerHandItem(player);
    return handItem && ActorManager::getActor(*handItem).get() == &gun;
}

bool isReloading(Player& player) { return gunRuntimeState().isReloading(idOf(player)); }

bool canFire(Player& player, GunActor const& gun) { return GunRaiseSystem::isRaised(player) && gun.fireCooldownLeft() == 0; }

// During a match only its living players; in the lobby everybody who was given a gun to test.
bool mayShoot(Player& player) { return combatRules().inLobby() || MemberManager::isFighting(player); }

// A gun that fires on by itself goes on firing. The slot change event comes with the next level tick: until then isRaised()
// is what stops the old gun.
bool keepsFiring(Player& player, GunActor const& gun) {
    return mayShoot(player) && holdsGun(player, gun) && GunRaiseSystem::isRaised(player) && !isReloading(player);
}

void workBoltLater(PlayerId id, std::shared_ptr<GunActor> const& actor) {
    preciseClock::scheduler().runTimeout(
        [id, actor] {
            auto* player = findPlayer(id);
            if (!player || !hasLivingBody(*player) || !holdsGun(*player, *actor) || !GunRaiseSystem::isRaised(*player)) return;
            if (isReloading(*player)) return;
            GunAnimations::playGunBoltAnimation(*player, *actor);
        },
        preciseClock::steps(GunAnimations::BOLT_DELAY_MS)
    );
}

void shootBullets(Player& shooter, GunActor const& gun, BulletSystem::Shot const& shot, FiringLog::Fired const& fired) {
    std::optional<BulletSystem::BulletHit> hit; // an enemy
    for (int i = 0; i < gun.config.fire.bulletSpread; ++i) {
        auto  bullet = BulletSystem::shoot(shooter, gun, shot);
        auto* target = bullet ? findPlayer(bullet->target) : nullptr;
        if (target && MemberManager::getPlayerTeam(*target) != MemberManager::getPlayerTeam(shooter)) hit = bullet;
    }
    FiringLog::shot(shooter, fired, shot.view, hit);
}

// Quietly, when a shot out of the scope has become accurate: as soon as the gun can fire, too.
TaskId clickWhenAccurate(PlayerId id, std::shared_ptr<GunActor> const& actor) {
    auto const& rule = actor->config.triggerSpread;
    if (!rule || rule->scopeTime <= 0) return kNoTask;
    auto readyAt = preciseClock::nowMs() + rule->scopeTime;
    auto done    = std::make_shared<bool>(false);
    return preciseClock::scheduler().runInterval([id, actor, readyAt, done] {
        if (*done || preciseClock::nowMs() < readyAt) return;
        auto* player = findPlayer(id);
        if (!player || !holdsGun(*player, *actor) || !canFire(*player, *actor) || isReloading(*player) || actor->ammo <= 0) return;
        Sound::playTo("random.click", *player, SoundOptions{.volume = 0.4f, .pitch = 1.6f});
        *done = true;
    });
}

// `scopedMs`: how long the scope has been open, for guns that fire on release.
bool fire(Player& player, std::shared_ptr<GunActor> const& gunActor, bool firstOfPress, int scopedMs = 0) {
    if (gunActor->ammo <= 0) {
        Sound::playTo("xblockfire.empty_gun", player);
        return false;
    }

    gunActor->ammo--;
    auto             spray  = gunActor->countShot();
    auto             spread = ShotSpread::of(player, *gunActor, spray.number, scopedMs);
    bool             climbs = Recoil::climbs(*gunActor);
    bool             kicks  = climbs && Recoil::mode() == Recoil::Mode::View;
    auto             shot   = BulletSystem::prepare(player, spread.radians, climbs && !kicks ? spray.climb : 0);
    FiringLog::Fired fired{
        .gun         = gunActor->config.id,
        .spread      = spread,
        .ruled       = gunActor->config.triggerSpread.has_value(),
        .shotOfSpray = spray.number,
        .climb       = climbs ? std::optional(spray.climb) : std::nullopt,
        .held        = isUsingItem(player),
        .feet        = shot.feet,
        .eye         = shot.eye,
    };
    AimSync::aim(player, firstOfPress, [gunActor, shot, fired, rise = kicks ? std::optional(spray.rise) : std::nullopt](Player& shooter, Vec3 const& view, double waitedMs) mutable {
        shot.view     = view;
        shot.waitedMs = waitedMs;
        // With the newest input there is, the one that has told the direction. Before the bullets, which may end the match.
        if (rise) fired.sentPitch = ViewKick::shot(shooter, *rise);
        shootBullets(shooter, *gunActor, shot, fired);
    });

    GunAnimations::playGunFireAnimation(player, *gunActor, firstOfPress, spread.wide() && !climbs);
    if (gunActor->config.fire.workedByHand) workBoltLater(idOf(player), gunActor);
    if (!gunActor->config.fire.silenced) gameEvents::loudShot().emit(player);
    return true;
}

void fullAutoFire(Player& player, std::shared_ptr<GunActor> const& actor) {
    PlayerId id       = idOf(player);
    int      fireRate = actor->config.fire.rate;
    if (!GunRaiseSystem::isRaised(player) || gunRuntimeState().hasFullAutoTask(id)) return;

    auto shoot = [id, actor] {
        auto* p = findPlayer(id);
        if (!p || !keepsFiring(*p, *actor)) {
            gunRuntimeState().stopFiring(id);
            return false;
        }
        if (fire(*p, actor, false)) actor->startFireCooldown(); // each shot: a new press must not come sooner either
        return true;
    };
    auto keepFiring = [id, shoot, fireRate] {
        gunRuntimeState().setFullAutoTask(
            id,
            preciseClock::scheduler().runInterval([shoot] { shoot(); }, preciseClock::steps(fireRate))
        );
    };

    // Pressed again right after a shot: the trigger is held, so fire as soon as the gun is ready.
    if (int left = actor->fireCooldownLeft(); left > 0) {
        gunRuntimeState().setFullAutoTask(id, preciseClock::scheduler().runTimeout([shoot, keepFiring] {
            if (shoot()) keepFiring();
        }, left));
        return;
    }
    if (fire(player, actor, true)) actor->startFireCooldown(); // empty: a reload need not wait
    keepFiring();
}

void burstFire(Player& player, std::shared_ptr<GunActor> const& actor) {
    PlayerId    id     = idOf(player);
    auto const& config = actor->config.fire;
    if (!canFire(player, *actor) || gunRuntimeState().hasFullAutoTask(id)) return;

    if (!fire(player, actor, true)) return;
    actor->startFireCooldown();
    emitCooldown(player, *actor);

    auto left = std::make_shared<int>(config.burstCount - 1);
    if (*left <= 0) return;
    TaskId taskId = preciseClock::scheduler().runInterval(
        [id, actor, left] {
            auto* p  = findPlayer(id);
            bool  go = p && prop::nativeBool(*p, prop::kCanUseItem).value_or(false) && keepsFiring(*p, *actor)
                    && fire(*p, actor, false);
            if (!go || --*left <= 0) gunRuntimeState().stopFiring(id);
        },
        preciseClock::steps(config.burstInterval)
    );
    gunRuntimeState().setFullAutoTask(id, taskId, true);
}

void singleFire(Player& player, std::shared_ptr<GunActor> const& actor, int scopedMs = 0) {
    if (!canFire(player, *actor)) return;
    if (!fire(player, actor, true, scopedMs)) return; // empty: a reload need not wait
    actor->startFireCooldown();
    emitCooldown(player, *actor);
}

void pullTrigger(Player& player, std::shared_ptr<GunActor> const& actor) {
    switch (actor->config.fire.mode) {
    case FireModeEnum::FullyAuto: fullAutoFire(player, actor); break;
    case FireModeEnum::Burst: burstFire(player, actor); break;
    case FireModeEnum::SemiAuto:
        if (!actor->config.fire.releaseToFire) return singleFire(player, actor);
        // Sent again while it is held: the scope has been open since the first time.
        if (isUsingItem(player) && gunRuntimeState().hasPendingReleaseFire(idOf(player), *actor)) return;
        gunRuntimeState().setPendingReleaseFire(idOf(player), actor, clickWhenAccurate(idOf(player), actor));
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
        if (!actor || !mayShoot(player)) return;
        if (isReloading(player) && !actor->config.fire.releaseToFire) return;

        pullTrigger(player, actor);
    });

    // emitted before itemStopUse
    gSubs.add(events::itemReleaseUse(), [](Player& player, ItemStack const&, int) {
        auto [actor, sinceMs, task] = gunRuntimeState().consumePendingReleaseFire(idOf(player));
        if (!actor || !holdsGun(player, *actor)) return; // killed or re-equipped with the scope open
        if (mayShoot(player) && !isReloading(player)) singleFire(player, actor, (int)(preciseClock::nowMs() - sinceMs));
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
