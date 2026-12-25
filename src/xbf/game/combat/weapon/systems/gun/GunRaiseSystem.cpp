#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>

namespace xbf::game::GunRaiseSystem {

namespace {
Subs                                  gSubs;
std::unordered_map<PlayerId, int64_t> gRaisedAt; // preciseClock ms
} // namespace

void init() {
    gSubs.add(events::hotbarSlotChange(), [](Player& player, int, int newSlot) { itemChanged(player, getSlot(player, newSlot)); });

    gSubs.add(events::playerLeave(), [](Player& player) {
        gunRuntimeState().cleanupPlayer(idOf(player));
        gRaisedAt.erase(idOf(player));
    });
}

void shutdown() {
    gSubs.clear();
    gRaisedAt.clear();
}

void itemChanged(Player& player, ItemStack const& item) {
    PlayerId id = idOf(player);
    gunRuntimeState().clearPendingReleaseFire(id);
    gunRuntimeState().stopFiring(id);
    GunReloadSystem::cancel(player);

    if (auto actor = ActorManager::getActor(item)) startRaise(player, *actor);
    else gameEvents::itemWait().emit({player, ItemWaitEvent::Kind::None}); // it was about the gun that was put away
}

void startRaise(Player& player, GunActor const& gunActor) {
    double raiseTime = gunActor.config.raiseTime;
    double cooldown  = gunActor.fireCooldownLeft() * preciseClock::STEP_MS; // it went on while the gun was put away

    gRaisedAt[idOf(player)] = preciseClock::nowMs() + gunActor.config.raiseTime;
    if (cooldown > raiseTime) {
        gameEvents::itemWait().emit({player, ItemWaitEvent::Kind::Cooldown, cooldown, (double)gunActor.config.fire.rate});
    } else {
        gameEvents::itemWait().emit({player, ItemWaitEvent::Kind::Raise, raiseTime, raiseTime});
    }
    GunAnimations::playGunRaiseAnimation(player, gunActor);
}

bool isRaised(Player& player) {
    if (events::slotChangePending(player)) return false; // selected in this very tick: startRaise() comes at its end
    auto it = gRaisedAt.find(idOf(player));
    return it == gRaisedAt.end() || preciseClock::nowMs() >= it->second;
}

} // namespace xbf::game::GunRaiseSystem
