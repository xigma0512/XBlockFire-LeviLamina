#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/actors/entity/grenade/GrenadeActors.h"

#include <memory>

namespace xbf::game {

// actors/ActorTypeTables.ts `GrenadeActorTable`: grenade type -> actor class. Creates the actor and registers it
// with the ActorManager (done by the EntityActor constructor in the original).
std::shared_ptr<GrenadeEntityActor> createGrenadeActor(GrenadeTypeEnum type, ActorId entityId, int throwingType);

} // namespace xbf::game
