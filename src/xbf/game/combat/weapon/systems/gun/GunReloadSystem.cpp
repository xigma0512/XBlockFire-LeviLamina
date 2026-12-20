#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunMagazineComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunReloadComponent.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Format.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <memory>

namespace xbf::game::GunReloadSystem {

namespace {
Subs gSubs;

bool isDeathmatchInfiniteAmmoActive() { return gameroom().gameMode() == GameModeEnum::Deathmatch; }

void setReloadState(Player& player, char const* state) { prop::setNative(player, prop::kStateReload, std::string(state)); }

// class GunReloadSystem in the original (one instance per event, wrapping the player).
class PlayerReload {
public:
    explicit PlayerReload(Player& player) : mPlayerId(idOf(player)) {}
    explicit PlayerReload(PlayerId id) : mPlayerId(id) {}

    void playerReload() {
        auto* player = findPlayer(mPlayerId);
        if (!player) return;

        // try { ... } catch { return this.cancelReload(); }  ->  explicit checks.
        auto const* handItem = getPlayerHandItem(*player);
        if (!handItem) return cancelReload();

        auto actor = ActorManager::getActor(*handItem);
        if (!actor) return cancelReload();

        if (!canReload(*player, *actor)) return cancelReload();

        startReload(*player, actor);
    }

    void cancelActiveReload() { cancelReload(); }

private:
    void startReload(Player& player, std::shared_ptr<ItemActor> const& actor) {
        auto* reloadComp = actor->getComponent<GunReloadComponent>();
        if (!reloadComp) return cancelReload();

        int      reloadTime = reloadComp->reload_time;
        uint64_t startTick  = scheduler().currentTick();
        PlayerId id         = mPlayerId;

        gunRuntimeState().stopFiring(id);

        TaskId progressBarTaskId = scheduler().runInterval(
            [id, startTick, reloadTime] {
                auto* p = findPlayer(id);
                if (!p) return;
                setActionBar(*p, progressBar(reloadTime, (double)(scheduler().currentTick() - startTick), 30));
            },
            1
        );

        TaskId timeoutTaskId = scheduler().runTimeout([id, actor] { PlayerReload(id).finishReload(actor); }, reloadTime);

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
            && (isDeathmatchInfiniteAmmoActive() || magazineComp->storageAmmo > 0);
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
        bool infiniteAmmo   = isDeathmatchInfiniteAmmoActive();
        int  ammoToTransfer = infiniteAmmo ? ammoNeeded : std::min(ammoNeeded, magazineComp->storageAmmo);

        magazineComp->ammo += ammoToTransfer;
        if (!infiniteAmmo) magazineComp->storageAmmo -= ammoToTransfer;

        if (auto* player = findPlayer(mPlayerId)) setReloadState(*player, GunReloadState::Success);
    }

    PlayerId mPlayerId;
};
} // namespace

void init() {
    // world.afterEvents.dataDrivenEntityTrigger (property:state.reload.pre_reload / .fail)
    events::watchPlayerProperty(prop::kStateReload);
    gSubs.add(
        events::playerPropertyChange(),
        [](Player& player, std::string const& name, std::string const&, std::string const& value) {
            if (name != prop::kStateReload) return;

            if (value == GunReloadState::PreReload) {
                PlayerReload(player).playerReload();
                return;
            }

            if (value == GunReloadState::Fail) {
                PlayerReload(player).cancelActiveReload();
            }
        }
    );
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::GunReloadSystem
