#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include <memory>

namespace xbf::game {

// systems/grenade/GrenadeRegistry.ts: `new Handler(new Actor(grenade))` for the grenade type.
std::shared_ptr<GrenadeHandler> createGrenadeHandler(GrenadeTypeEnum grenadeType, ActorId entityId, int throwingType);

} // namespace xbf::game
