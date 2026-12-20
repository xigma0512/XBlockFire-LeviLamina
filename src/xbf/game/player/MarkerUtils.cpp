#include "xbf/game/player/MarkerUtils.h"

#include "xbf/api/Actors.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/player/MemberManager.h"

#include <algorithm>

namespace xbf::game::MarkerUtils {

std::optional<MarkerTransform> getMarkerTransform(Player& viewer, Vec3 const& targetLocation) {
    Vec3 headLoc = headLocation(viewer);

    Vec3   eyeToTarget      = math::sub(targetLocation, headLoc);
    double distanceToTarget = math::length(eyeToTarget);

    if (distanceToTarget <= 2) return std::nullopt;

    BlockRayOptions options;
    options.maxDistance           = (float)distanceToTarget;
    options.includeLiquidBlocks   = false;
    options.includePassableBlocks = false;
    auto raycastResult            = getBlockFromRay(dimensionOf(viewer), headLoc, eyeToTarget, options);

    Vec3   finalLocation = targetLocation;
    double size          = 0.2;

    if (raycastResult) {
        auto const& blockLoc = raycastResult->block;
        auto const  face     = raycastResult->face;

        double hitX = blockLoc.x + raycastResult->faceLocation.x;
        double hitY = blockLoc.y + raycastResult->faceLocation.y;
        double hitZ = blockLoc.z + raycastResult->faceLocation.z;

        if (face == BlockFace::East) hitX = blockLoc.x + 1;
        else if (face == BlockFace::West) hitX = blockLoc.x;
        else if (face == BlockFace::Up) hitY = blockLoc.y + 1;
        else if (face == BlockFace::Down) hitY = blockLoc.y;
        else if (face == BlockFace::South) hitZ = blockLoc.z + 1;
        else if (face == BlockFace::North) hitZ = blockLoc.z;

        Vec3 hitLocation = math::v3(hitX, hitY, hitZ);

        Vec3 normal{0, 0, 0};
        switch (face) {
        case BlockFace::Up: normal = math::v3(0, 1, 0); break;
        case BlockFace::Down: normal = math::v3(0, -1, 0); break;
        case BlockFace::South: normal = math::v3(0, 0, 1); break;
        case BlockFace::North: normal = math::v3(0, 0, -1); break;
        case BlockFace::East: normal = math::v3(1, 0, 0); break;
        case BlockFace::West: normal = math::v3(-1, 0, 0); break;
        }
        Vec3 toViewerDir = math::normalize(math::sub(headLoc, hitLocation));

        finalLocation = math::add(hitLocation, math::add(math::scale(normal, 0.1), math::scale(toViewerDir, 0.1)));

        double distanceToParticle = math::distance(headLoc, finalLocation);
        size                      = 0.2 * (distanceToParticle / distanceToTarget);
        size                      = std::max(0.01, size);
    }

    return MarkerTransform{finalLocation, (float)size};
}

MolangFloats getVarMap(float size, Rgba const& color) {
    return {
        {"variable.color.r", color.red},
        {"variable.color.g", color.green},
        {"variable.color.b", color.blue},
        {"variable.color.a", color.alpha},
        {"variable.width", size},
        {"variable.height", size},
    };
}

void updateMark() {
    for (auto* viewer : MemberManager::getPlayers()) {
        auto team         = MemberManager::getPlayerTeam(*viewer);
        auto groupPlayers = MemberManager::getPlayers(PlayerOptions{.team = team, .is_alive = true});
        // PORTING.md principle 2: teammate particles are not drawn (xbf::xray replaces them).
        gameroom().activeMode().onAlliesMarkerUpdate(*viewer, groupPlayers);
    }
}

} // namespace xbf::game::MarkerUtils
