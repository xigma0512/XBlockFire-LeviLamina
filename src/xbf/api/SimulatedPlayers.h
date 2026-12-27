#pragma once

#include "xbf/api/Server.h"

#include <string>

class Actor;

namespace xbf {

// Players without a client (LeviLamina's SimulatedPlayer), in the overworld. nullptr when the game refuses.
Player*            spawnSimulatedPlayer(std::string const& name, Vec3 const& pos);
[[nodiscard]] bool isSimulated(Player const& player);
// Presses "Respawn" for it. False when it is no simulated player or not dead.
bool respawnSimulated(Player& player);
// Fires playerLeave. Nothing when it is no simulated player.
void disconnectSimulated(Player& player);

// What the client of a simulated player would do. They do nothing for other players.
namespace simulated {
constexpr double SLOWS_DOWN = 1; // blocks before the target: from there on its speed is the share that is left (measured)
// In a straight line, up to small steps; does not turn. `pace`: share of its walking speed. An item in use does not slow it down.
void walkTo(Player& player, Vec3 const& target, double pace = 1);
void stopWalking(Player& player);
void jump(Player& player);
void sneak(Player& player, bool on);
void lookAt(Player& player, Vec3 const& point); // from the next tick on
void selectSlot(Player& player, int slot);
void use(Player& player);     // presses the use button with the item in the hand; events::itemUse comes with it
void release(Player& player); // and lets it go
void drop(Player& player);    // drop key
void attack(Player& player, Actor& target);
} // namespace simulated

} // namespace xbf
