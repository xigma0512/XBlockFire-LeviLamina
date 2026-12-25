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
// Ticks from an overhand throw to the effect, by shop product id; 0: when it lands, or it is no grenade.
int                             fuseOf(std::string const& productId);
void                            clearAll(); // removes the grenades in flight

} // namespace GrenadeSystem

} // namespace xbf::game
