#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunRaiseComponent.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/ui/hud/views/GunFireCooldownView.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <unordered_map>

namespace xbf::game::GunRaiseSystem {

namespace {
constexpr int DEFAULT_RAISE_TIME = 8;

Subs gSubs;

// Simulation of player.startItemCooldown / getItemCooldown for the 'xblockfire:raise_gun' category: no item declares
// the cooldown component, so the cooldown is purely server tracked (end tick per player).
std::unordered_map<PlayerId, uint64_t> gRaiseCooldownEnd;

void startItemCooldown(PlayerId id, int ticks) { gRaiseCooldownEnd[id] = scheduler().currentTick() + (uint64_t)ticks; }

int getItemCooldown(PlayerId id) {
    auto it = gRaiseCooldownEnd.find(id);
    if (it == gRaiseCooldownEnd.end()) return 0;
    uint64_t now = scheduler().currentTick();
    return it->second > now ? (int)(it->second - now) : 0;
}

int getRaiseTime(ItemActor const& gunActor) {
    auto* raiseComp = gunActor.getComponent<GunRaiseComponent>();
    return raiseComp ? raiseComp->raise_time : DEFAULT_RAISE_TIME;
}
} // namespace

void init() {
    gSubs.add(events::hotbarSlotChange(), [](Player& player, int, int newSlot) {
        PlayerId id = idOf(player);
        gunRuntimeState().clearPendingReleaseFire(id);
        gunRuntimeState().stopFiring(id);
        auto reloadSession = gunRuntimeState().cancelReload(id);
        if (reloadSession && reloadSession->reloadSound) stopSound(player, *reloadSession->reloadSound);
        if (reloadSession) prop::setNative(player, prop::kStateReload, std::string(GunReloadState::Fail));

        auto const& item = getSlot(player, newSlot);
        if (isEmpty(item)) return;

        auto actor = ActorManager::getActor(item);
        if (!actor || !actor->hasComponent(ComponentId::Gun)) return;

        startRaise(player, *actor);
    });

    // world.beforeEvents.playerLeave
    gSubs.add(events::playerLeave(), [](Player& player) {
        gunRuntimeState().cleanupPlayer(idOf(player));
        gRaiseCooldownEnd.erase(idOf(player));
    });
}

void shutdown() {
    gSubs.clear();
    gRaiseCooldownEnd.clear();
}

void startRaise(Player& player, ItemActor const& gunActor) {
    int raiseTime = getRaiseTime(gunActor);
    if (raiseTime <= 0) return;

    PlayerId id = idOf(player);
    startItemCooldown(id, raiseTime);
    gunRuntimeState().setRaiseDuration(id, raiseTime);
    GunFireCooldownView::startRaise(player, raiseTime);
    GunAnimations::playGunRaiseAnimation(player, gunActor);
}

bool isRaised(Player& player) {
    PlayerId id = idOf(player);
    return gunRuntimeState().isRaiseComplete(id, getItemCooldown(id));
}

void cleanupPlayer(PlayerId playerId) { gunRuntimeState().clearRaiseDuration(playerId); }

} // namespace xbf::game::GunRaiseSystem
