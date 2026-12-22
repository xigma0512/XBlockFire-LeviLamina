#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h"

#include <memory>

namespace xbf::game {

// The handler of the grenade type, with its actor.
std::shared_ptr<GrenadeHandler> createGrenadeHandler(GrenadeTypeEnum grenadeType, ActorId entityId, int throwingType);

} // namespace xbf::game
