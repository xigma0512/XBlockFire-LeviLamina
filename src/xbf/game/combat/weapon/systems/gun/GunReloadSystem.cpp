#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Format.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/MemberManager.h"

#include <algorithm>
#include <memory>

namespace xbf::game::GunReloadSystem {

namespace {
Subs gSubs;

void setReloadState(Player& player, char const* state) { prop::setNative(player, prop::kStateReload, std::string(state)); }

bool canReload(Player& player, GunActor const& actor) {
    if (!GunRaiseSystem::isRaised(player)) return false;
    if (gunRuntimeState().isReloading(idOf(player))) return false;
    return actor.ammo < actor.config.magazine.ammo && (combatRules().infiniteSpareAmmo(actor.room) || actor.storageAmmo > 0);
}

void finishReload(PlayerId id, GunActor& actor) {
    if (!gunRuntimeState().completeReload(id)) return;

    int needed = actor.config.magazine.ammo - actor.ammo;
    if (!combatRules().infiniteSpareAmmo(actor.room)) {
        needed = std::min(needed, actor.storageAmmo);
        actor.storageAmmo -= needed;
    }
    actor.ammo += needed;

    if (auto* player = findPlayer(id)) setReloadState(*player, GunReloadState::Success);
}

void startReload(Player& player, std::shared_ptr<GunActor> const& actor) {
    PlayerId id         = idOf(player);
    int      reloadTime = actor->config.reloadTime;
    auto     startMs    = preciseClock::nowMs();

    gunRuntimeState().stopFiring(id);

    TaskId progressTaskId = scheduler().runInterval([id] {
        if (auto* p = findPlayer(id)) setActionBar(*p, progress(*p));
    });
    TaskId timeoutTaskId = preciseClock::scheduler().runTimeout([id, actor] { finishReload(id, *actor); }, preciseClock::steps(reloadTime));
    gunRuntimeState().setReloadSession(id, ReloadSession{timeoutTaskId, progressTaskId, "xblockfire.reload." + actor->config.id, startMs, reloadTime});

    setReloadState(player, GunReloadState::Reloading);
    GunAnimations::playGunReloadAnimation(player, *actor);
}

// Drop key: start a reload when possible, otherwise do nothing (no "fail" feedback for a plain key press). Right after a
// shot it starts once the gun could fire again: the bolt has to be worked first.
void requestReload(Player& player, GunActor const* onlyFor = nullptr) {
    auto const* handItem = getPlayerHandItem(player);
    auto        actor    = handItem ? ActorManager::getActor(*handItem) : nullptr;
    if (!actor || (onlyFor && actor.get() != onlyFor) || !canReload(player, *actor)) return;

    int cooldown = actor->fireCooldownLeft();
    if (cooldown == 0) return startReload(player, actor);
    PlayerId id = idOf(player);
    gunRuntimeState().setPendingReload(id, preciseClock::scheduler().runTimeout([id, actor] { // another gun may have been picked up meanwhile
        if (auto* p = findPlayer(id); p && hasLivingBody(*p)) requestReload(*p, actor.get());
    }, cooldown));
}

bool holdsActor(Player& player, std::string const& uuid) {
    for (int slot = 0, n = inventorySize(player); slot < n; ++slot) {
        auto actor = ActorManager::getActor(getSlot(player, slot));
        if (actor && actor->uuid == uuid) return true;
    }
    return false;
}

// Drop key reload: Player::drop of a gun is cancelled (nothing spawns) and turned into a reload. The client's drop
// request takes the gun out of its slot as part of the same packet, so it is put back right after that packet (no
// tick sees the hand empty: the behavior pack would fail a running reload, the raise system would see a switch).
bool onPlayerDrop(Player& player, ItemStack const& item) {
    if (!hasLivingBody(player)) return false;
    auto actor = ActorManager::getActor(item);
    if (!actor) return false;

    PlayerId id   = idOf(player);
    int      from = selectedSlot(player);
    events::runAfterPacket([id, from, copy = item, uuid = actor->uuid, actor] {
        auto* p = findPlayer(id);
        if (!p || !hasLivingBody(*p)) return;               // died meanwhile: the death handler owns the inventory
        if (!ActorManager::getActor(copy)) return;           // re-created meanwhile (round reset): this copy is stale
        if (!holdsActor(*p, uuid)) {
            int target = -1;
            if (auto home = GunSlotGuard::homeSlot(copy); home && isEmpty(getSlot(*p, *home))) target = *home;
            else if (isEmpty(getSlot(*p, from))) target = from;
            for (int s = 0, n = inventorySize(*p); s < n && target < 0; ++s)
                if (isEmpty(getSlot(*p, s))) target = s;
            if (target < 0) return; // no room at all (cannot happen with a 36-slot inventory holding < 36 items)
            setSlot(*p, target, copy);
        }
        // Q also interrupts: stop full-auto fire, disarm a scoped AWP (a later release must not fire), end the item
        // use, and stop the client predicting a shot for the gun that is about to reload.
        gunRuntimeState().stopFiring(id);
        gunRuntimeState().clearPendingReleaseFire(id);
        // Not for automatic guns that slow the shooter down while the trigger is held (movement_modifier): the client goes
        // on holding it, and would walk slower than the server thinks.
        if (isUsingItem(*p) && actor->config.fire.walkWhenHeld == 1) stopUsingItem(*p);
        FirePrediction::suppress(*p);
        requestReload(*p); // no-op while already reloading
    });
    return true;
}
} // namespace

void init() {
    events::setPlayerDropHandler(onPlayerDrop);
    // the behavior pack fails a running reload on weapon switch / death (property:state.reload.fail)
    events::watchPlayerProperty(prop::kStateReload);
    gSubs.add(
        events::playerPropertyChange(),
        [](Player& player, std::string const& name, std::string const&, std::string const& value) {
            if (name != prop::kStateReload || value != GunReloadState::Fail) return;
            if (!cancel(player)) setReloadState(player, GunReloadState::Fail);
        }
    );
}

void shutdown() {
    events::setPlayerDropHandler({});
    gSubs.clear();
}

std::string progress(Player const& player) {
    auto const* session = gunRuntimeState().reloadSession(idOf(player));
    return session ? progressBar(session->duration, (double)(preciseClock::nowMs() - session->startMs), 30) : std::string{};
}

bool cancel(Player& player) {
    auto session = gunRuntimeState().cancelReload(idOf(player));
    if (!session) return false;
    Sound::stopOwn(session->reloadSound, player, MemberManager::getPlayers(MemberManager::roomOf(player)));
    setActionBar(player, ""); // the client keeps the bar for some seconds, and only a gun in the hand would replace it
    setReloadState(player, GunReloadState::Fail);
    return true;
}

} // namespace xbf::game::GunReloadSystem
