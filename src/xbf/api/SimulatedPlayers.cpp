#include "xbf/api/SimulatedPlayers.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/server/sim/LookDuration.h"
#include "mc/world/actor/player/Player.h"

namespace xbf {

Player* spawnSimulatedPlayer(std::string const& name, Vec3 const& pos) {
    auto player = SimulatedPlayer::create(name, pos, 0);
    return player ? &*player : nullptr;
}

bool isSimulated(Player const& player) { return player.isSimulatedPlayer(); }

bool respawnSimulated(Player& player) {
    return isSimulated(player) && !player.isAlive() && static_cast<SimulatedPlayer&>(player).simulateRespawn();
}

void disconnectSimulated(Player& player) {
    if (isSimulated(player)) static_cast<SimulatedPlayer&>(player).simulateDisconnect();
}

namespace simulated {

namespace {
SimulatedPlayer* of(Player& player) { return isSimulated(player) ? static_cast<SimulatedPlayer*>(&player) : nullptr; }
} // namespace

void walkTo(Player& player, Vec3 const& target, double pace) {
    if (auto* p = of(player)) p->simulateMoveToLocation(target, (float)pace, false);
}

void stopWalking(Player& player) {
    if (auto* p = of(player)) p->simulateStopMoving();
}

void jump(Player& player) {
    if (auto* p = of(player)) p->simulateJump();
}

void sneak(Player& player, bool on) {
    if (auto* p = of(player)) p->setSneaking(on);
}

void lookAt(Player& player, Vec3 const& point) {
    if (auto* p = of(player)) p->simulateLookAt(point, sim::LookDuration::Instant);
}

void selectSlot(Player& player, int slot) {
    if (auto* p = of(player)) p->setSelectedSlot(slot);
}

void use(Player& player) {
    auto* p = of(player);
    if (!p || isEmpty(mainhandItem(player))) return;
    // Comes from the packet of a client: the game does not call it here.
    ItemStack       item = mainhandItem(player);
    events::ItemUse event{player, item};
    events::itemUse().emit(event);
    if (!event.cancel) p->simulateUseItemInSlot(selectedSlot(player));
}

void release(Player& player) {
    if (auto* p = of(player)) p->simulateStopUsingItem();
}

void drop(Player& player) {
    if (auto* p = of(player)) p->simulateDropSelectedItem();
}

void attack(Player& player, Actor& target) {
    if (auto* p = of(player)) p->simulateAttack(&target);
}

} // namespace simulated

} // namespace xbf
