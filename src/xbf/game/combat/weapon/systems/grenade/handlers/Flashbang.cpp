#include "xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashbangBlind.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/player/MemberManager.h"

#include <vector>

namespace xbf::game {

void FlashbangHandler::execute() {
    auto* entity = findActor(entityId());
    if (!entity || !isValid(entity)) {
        GrenadeSystem::removeHandler(entityId());
        return;
    }
    Vec3 grenadeLocation = location(*entity);

    std::vector<PlayerId> ids;
    for (auto* player : MemberManager::getPlayers({.is_alive = true})) ids.push_back(idOf(*player));

    for (PlayerId id : ids) {
        auto* player = findPlayer(id);
        if (!player) continue;

        // detectObstacle
        Vec3   eyeLocation   = math::add(headLocation(*player), math::v3(0, 0.1, 0));
        Vec3   connectVector = math::sub(grenadeLocation, eyeLocation);
        double magnitude     = math::length(connectVector);
        bool   blocked       = false;
        if (magnitude > 0) {
            blocked = getBlockFromRay(
                          dimensionOf(*player),
                          eyeLocation,
                          math::normalize(connectVector),
                          BlockRayOptions{.maxDistance = (float)magnitude, .includeLiquidBlocks = false}
                      )
                          .has_value();
        }
        if (blocked) continue;

        // getBlindLevel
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

        // applyBlindEffect
        cameraFade(*player, 0.1f, (float)duration, (float)fadeOut, 1.0f, 0.95f, 0.95f);
        FlashGlow::start(*player, duration, fadeOut);
    }

    GrenadeHandler::execute();
}

} // namespace xbf::game
