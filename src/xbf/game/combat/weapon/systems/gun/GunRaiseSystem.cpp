#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"

#include "xbf/api/Events.h"
#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>

namespace xbf::game::GunRaiseSystem {

namespace {
Subs                                  gSubs;
std::unordered_map<PlayerId, int64_t> gRaisedAt; // preciseClock ms

// The resource pack draws the gun at every new number of it (tools/rp/gen_gun_anim.py): the gun (gunNumber) * 16 + a counter.
// The counter goes on from the number that the client has, so the next one always differs, also after watching a teammate
// (TeammateView copies theirs). Told at once, as the client is waiting for it; whoever watches gets it with the next tick.
void tellRaise(Player& player, GunActor const& gunActor) {
    int before = prop::nativeInt(player, prop::kRaiseSeq).value_or(0);
    int value  = gunNumber(gunActor.config.id) * 16 + (before + 1) % 16;
    if (!setPropertyNow(player, prop::kRaiseSeq, value)) prop::setNative(player, prop::kRaiseSeq, value);
}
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
    tellRaise(player, gunActor);
    GunAnimations::playGunRaiseAnimation(player, gunActor);
}

bool isRaised(Player& player) {
    if (events::slotChangePending(player)) return false; // selected in this very tick: startRaise() comes at its end
    auto it = gRaisedAt.find(idOf(player));
    return it == gRaisedAt.end() || preciseClock::nowMs() >= it->second;
}

} // namespace xbf::game::GunRaiseSystem
