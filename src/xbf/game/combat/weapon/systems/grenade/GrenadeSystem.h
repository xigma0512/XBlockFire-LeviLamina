#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include <memory>
#include <string>

namespace xbf::game {

// Grenade entity id -> handler.
namespace GrenadeSystem {

// Subscribes actorSpawn (creates the handler) and actorRemoved (drops handlers of despawned grenades).
void init();
void shutdown();

std::shared_ptr<GrenadeHandler> getHandler(ActorId entityId);
void                            removeHandler(ActorId entityId);
// When one thrown overhand goes off, by shop product id.
GrenadeFlight::Trigger          triggerOf(std::string const& productId);
void                            clearAll(RoomId room); // removes its grenades in flight

} // namespace GrenadeSystem

} // namespace xbf::game
