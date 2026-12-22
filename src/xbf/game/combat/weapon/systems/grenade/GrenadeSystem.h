#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include <memory>

namespace xbf::game {

// Grenade entity id -> handler.
namespace GrenadeSystem {

// Subscribes actorSpawn (creates the handler) and actorRemoved (drops handlers of despawned grenades).
void init();
void shutdown();

std::shared_ptr<GrenadeHandler> getHandler(ActorId entityId);
void                            setHandler(ActorId entityId, std::shared_ptr<GrenadeHandler> handler);
void                            removeHandler(ActorId entityId);
void                            clearAll(); // removes the grenades in flight

} // namespace GrenadeSystem

} // namespace xbf::game
