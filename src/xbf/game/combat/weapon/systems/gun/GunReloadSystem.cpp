#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunMagazineComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunReloadComponent.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Format.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <memory>

namespace xbf::game::GunReloadSystem {

namespace {
Subs gSubs;

void setReloadState(Player& player, char const* state) { prop::setNative(player, prop::kStateReload, std::string(state)); }

// class GunReloadSystem in the original (one instance per event, wrapping the player).
class PlayerReload {
public:
    explicit PlayerReload(Player& player) : mPlayerId(idOf(player)) {}
    explicit PlayerReload(PlayerId id) : mPlayerId(id) {}

    void cancelActiveReload() { cancelReload(); }

    // Drop key: start a reload when possible, otherwise do nothing (no "fail" feedback for a plain key press).
    void requestReload() {
        auto* player = findPlayer(mPlayerId);
        if (!player) return;
        auto const* handItem = getPlayerHandItem(*player);
        if (!handItem) return;
        auto actor = ActorManager::getActor(*handItem);
        if (!actor || !actor->hasComponent(ComponentId::Gun)) return;
        if (!canReload(*player, *actor)) return;
        startReload(*player, actor);
    }

private:
    void startReload(Player& player, std::shared_ptr<ItemActor> const& actor) {
        auto* reloadComp = actor->getComponent<GunReloadComponent>();
        if (!reloadComp) return cancelReload();

        int      reloadTime = reloadComp->reload_time;
        auto     startMs    = preciseClock::nowMs();
        PlayerId id         = mPlayerId;

        gunRuntimeState().stopFiring(id);

        TaskId progressBarTaskId = scheduler().runInterval(
            [id, startMs, reloadTime] {
                auto* p = findPlayer(id);
                if (!p) return;
                setActionBar(*p, progressBar(reloadTime, (double)(preciseClock::nowMs() - startMs), 30));
            },
            1
        );

        TaskId timeoutTaskId = preciseClock::scheduler().runTimeout(
            [id, actor] { PlayerReload(id).finishReload(actor); }, preciseClock::steps(reloadTime)
        );

        gunRuntimeState().setReloadSession(
            id,
            ReloadSession{
                .timeoutTaskId  = timeoutTaskId,
                .progressTaskId = progressBarTaskId,
                .reloadSound    = "xblockfire.reload." + actor->typeId,
            }
        );

        setReloadState(player, GunReloadState::Reloading);
        GunAnimations::playGunReloadAnimation(player, *actor);
    }

    bool canReload(Player& player, ItemActor const& actor) {
        if (!GunRaiseSystem::isRaised(player)) return false;

        auto isReloading = prop::nativeString(player, prop::kStateReload);
        if (isReloading == GunReloadState::Reloading) return false;

        auto* magazineComp = actor.getComponent<GunMagazineComponent>();
        if (!magazineComp) return false;

        return magazineComp->ammo < magazineComp->capacity
            && (hasInfiniteSpareAmmo() || magazineComp->storageAmmo > 0);
    }

    void cancelReload() {
        auto session = gunRuntimeState().cancelReload(mPlayerId);
        auto* player = findPlayer(mPlayerId);
        if (!player) return;
        if (session && session->reloadSound) stopSound(*player, *session->reloadSound);

        setReloadState(*player, GunReloadState::Fail);
    }

    void finishReload(std::shared_ptr<ItemActor> const& actor) {
        auto session = gunRuntimeState().completeReload(mPlayerId);
        if (!session) return;

        complete(*actor);
    }

    void complete(ItemActor& actor) {
        auto* magazineComp = actor.getComponent<GunMagazineComponent>();
        if (!magazineComp) return cancelReload();

        int  ammoNeeded     = magazineComp->capacity - magazineComp->ammo;
        bool infiniteAmmo   = hasInfiniteSpareAmmo();
        int  ammoToTransfer = infiniteAmmo ? ammoNeeded : std::min(ammoNeeded, magazineComp->storageAmmo);

        magazineComp->ammo += ammoToTransfer;
        if (!infiniteAmmo) magazineComp->storageAmmo -= ammoToTransfer;

        if (auto* player = findPlayer(mPlayerId)) setReloadState(*player, GunReloadState::Success);
    }

    PlayerId mPlayerId;
};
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
    if (!player.isAlive()) return false;
    auto actor = ActorManager::getActor(item);
    if (!actor || !actor->hasComponent(ComponentId::Gun)) return false;

    PlayerId id   = idOf(player);
    int      from = selectedSlot(player);
    events::runAfterPacket([id, from, copy = item, uuid = actor->uuid] {
        auto* p = findPlayer(id);
        if (!p || !p->isAlive()) return;                    // died meanwhile: the death handler owns the inventory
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
        if (p->getItemUseDuration() > 0) p->stopUsingItem();
        FirePrediction::suppress(*p);
        PlayerReload(id).requestReload(); // no-op while already reloading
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
            if (name != prop::kStateReload) return;

            if (value == GunReloadState::Fail) {
                PlayerReload(player).cancelActiveReload();
            }
        }
    );
}

void shutdown() {
    events::setPlayerDropHandler({});
    gSubs.clear();
}

bool hasInfiniteSpareAmmo() {
    return gameroom().gameMode() == GameModeEnum::Deathmatch || PhaseManager::inLobby();
}

} // namespace xbf::game::GunReloadSystem
