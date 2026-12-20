#include "xbf/game/combat/weapon/actors/ActorTypeTables.h"

#include "xbf/game/combat/weapon/systems/ActorManager.h"

namespace xbf::game {

std::shared_ptr<GrenadeEntityActor> createGrenadeActor(GrenadeTypeEnum type, ActorId entityId, int throwingType) {
    std::shared_ptr<GrenadeEntityActor> actor;
    switch (type) {
    case GrenadeTypeEnum::Flashbang: actor = std::make_shared<Flashbang>(entityId, throwingType); break;
    case GrenadeTypeEnum::SmokeGrenade: actor = std::make_shared<SmokeGrenade>(entityId, throwingType); break;
    case GrenadeTypeEnum::Fragmentation: actor = std::make_shared<Fragmentation>(entityId, throwingType); break;
    case GrenadeTypeEnum::IncendiaryGrenade: actor = std::make_shared<IncendiaryGrenade>(entityId, throwingType); break;
    }
    if (actor) ActorManager::setActor(entityId, actor);
    return actor;
}

} // namespace xbf::game
