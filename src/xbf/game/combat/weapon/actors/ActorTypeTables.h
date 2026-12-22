#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/actors/entity/grenade/GrenadeActors.h"

#include <memory>

namespace xbf::game {

// Creates the actor of the grenade type and registers it with the ActorManager.
std::shared_ptr<GrenadeEntityActor> createGrenadeActor(GrenadeTypeEnum type, ActorId entityId, int throwingType);

} // namespace xbf::game
