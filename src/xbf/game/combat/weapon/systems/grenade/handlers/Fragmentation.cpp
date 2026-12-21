#include "xbf/game/combat/weapon/systems/grenade/handlers/Fragmentation.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/explosion/ExplosionSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

namespace xbf::game {

namespace {
constexpr double FRAGMENTATION_EXPLOSION_RADIUS = 5.5;
constexpr double FRAGMENTATION_MAX_DAMAGE       = 30;
constexpr double FRAGMENTATION_MIN_DAMAGE       = 5;
} // namespace

void FragmentationHandler::execute() {
    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return;
    }

    ExplosionSystem::explode(ExplosionSystemOptions{
        .dimension     = dimensionOf(*entity),
        .location      = location(*entity),
        .radius        = FRAGMENTATION_EXPLOSION_RADIUS,
        .minDamage     = FRAGMENTATION_MIN_DAMAGE,
        .maxDamage     = FRAGMENTATION_MAX_DAMAGE,
        .source        = entityId(),
        .sourcePlayer  = ownerId, // PORT-FIX: credit the thrower (the original passed no source: no kill feed)
        .weapon        = "fragmentation",
        .particleType  = "minecraft:huge_explosion_emitter",
        .particleCount = 3,
        // Original quirk kept: 'FRAG_EXPLODE' is not a defined sound id (silent); the audible sound is the base one.
        .soundId       = "FRAG_EXPLODE",
        .obstacleBlocked = true,
    });

    GrenadeHandler::execute();
}

} // namespace xbf::game
