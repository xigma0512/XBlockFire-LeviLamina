#pragma once

#include "xbf/api/Server.h"

#include <string>

namespace xbf {

// Players without a client (LeviLamina's SimulatedPlayer), in the overworld. nullptr when the game refuses.
Player*            spawnSimulatedPlayer(std::string const& name, Vec3 const& pos);
[[nodiscard]] bool isSimulated(Player const& player);
// Presses "Respawn" for it. False when it is no simulated player or not dead.
bool respawnSimulated(Player& player);
// Fires playerLeave. Nothing when it is no simulated player.
void disconnectSimulated(Player& player);

} // namespace xbf
