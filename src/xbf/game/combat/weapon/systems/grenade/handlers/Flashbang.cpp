#include "xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/explosion/ExplosionSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashbangBlind.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/RoomAudience.h"

namespace xbf::game {

namespace {
constexpr double RANGE = 85; // blocks: weaker and weaker up to there
}

void FlashbangHandler::execute() {
    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return;
    }
    Vec3 grenadeLocation = location(*entity);
    RoomAudience::particle(room, dimensionOf(*entity), "xblockfire:flash_burst", math::add(grenadeLocation, math::v3(0, 0.3, 0)));

    for (auto* player : MemberManager::getPlayers(room, {.is_alive = true})) {
        Vec3 eyeLocation = math::add(headLocation(*player), math::v3(0, 0.1, 0));
        if (ExplosionSystem::isShielded(dimensionOf(*player), eyeLocation, grenadeLocation)) continue;

        Vec3   connect = math::sub(grenadeLocation, headLocation(*player));
        double deg     = calculateFacingAngleDegrees(viewDirection(*player), connect);

        double duration = 0.1;
        double fadeOut  = 1;
        for (auto const& level : kBlindLevels) {
            if (deg >= level.min && deg <= level.max) {
                duration = level.duration;
                fadeOut  = level.fadeOut;
                break;
            }
        }

        double strength = 1 - math::length(connect) / RANGE;
        if (strength > 0) FlashGlow::start(*player, duration * strength, fadeOut * strength);
    }

    GrenadeHandler::execute();
}

} // namespace xbf::game
