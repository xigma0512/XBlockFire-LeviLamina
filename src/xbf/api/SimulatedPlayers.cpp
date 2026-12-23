#include "xbf/api/SimulatedPlayers.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/server/SimulatedPlayer.h"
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

} // namespace xbf
