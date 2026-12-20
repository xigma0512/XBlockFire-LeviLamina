#include "xbf/game/combat/weapon/systems/grenade/GrenadeRegistry.h"

#include "xbf/game/combat/weapon/actors/ActorTypeTables.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Fragmentation.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h"

namespace xbf::game {

std::shared_ptr<GrenadeHandler> createGrenadeHandler(GrenadeTypeEnum grenadeType, ActorId entityId, int throwingType) {
    auto actor = createGrenadeActor(grenadeType, entityId, throwingType);
    if (!actor) return nullptr;

    switch (grenadeType) {
    case GrenadeTypeEnum::SmokeGrenade: return std::make_shared<SmokeGrenadeHandler>(actor);
    case GrenadeTypeEnum::Flashbang: return std::make_shared<FlashbangHandler>(actor);
    case GrenadeTypeEnum::Fragmentation: return std::make_shared<FragmentationHandler>(actor);
    case GrenadeTypeEnum::IncendiaryGrenade: return std::make_shared<IncendiaryGrenadeHandler>(actor);
    }
    return nullptr;
}

} // namespace xbf::game
