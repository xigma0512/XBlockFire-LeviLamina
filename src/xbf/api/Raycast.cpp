#include "xbf/api/Raycast.h"

#include "xbf/api/Math.h"
#include "xbf/api/Server.h"

#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/phys/AABB.h"
#include "mc/world/phys/HitResult.h"

#include <algorithm>
#include <cmath>

namespace xbf {

std::optional<BlockHit> getBlockFromRay(int dimId, Vec3 const& origin, Vec3 const& direction, float maxDistance) {
    auto* bs = blockSource(dimId);
    if (!bs) return std::nullopt;
    Vec3 dir = math::normalize(direction);
    if (math::length(dir) <= 0) return std::nullopt;

    // Not a distance: how many blocks the ray may step through. A diagonal one takes up to 1.73 per block of length.
    int maxSteps = 2 * (int)std::ceil(maxDistance) + 4;

    HitResult hit = bs->clip(
        origin,
        math::add(origin, math::scale(dir, maxDistance)),
        false, // no liquids
        ShapeType::Collision,
        maxSteps,
        false,
        false,
        nullptr,
        [](BlockSource const&, Block const&, bool) { return true; },
        false
    );
    if (hit.mType != HitResultType::Tile || math::distance(origin, hit.mPos) > maxDistance + 1e-3) return std::nullopt;
    return BlockHit{hit.mBlock, static_cast<BlockFace>(std::min<int>(hit.mFacing, 5)), hit.mPos};
}

bool isLineBlocked(int dimId, Vec3 const& a, Vec3 const& b) {
    constexpr double TOUCHING = 0.1;
    double           dist     = math::distance(a, b) - TOUCHING;
    if (dist <= 0) return false;
    return getBlockFromRay(dimId, a, math::sub(b, a), (float)dist).has_value();
}

std::vector<AABB> solidBoxes(int dimId, Vec3 const& min, Vec3 const& max) {
    std::vector<AABB> boxes;
    if (auto* bs = blockSource(dimId)) bs->fetchCollisionShapes(boxes, AABB{min, max}, false, {}, nullptr);
    return boxes;
}

bool areChunksLoaded(int dimId, BlockPos const& pos, int radius) {
    auto* bs = blockSource(dimId);
    return bs && bs->hasChunksAt(pos, radius, false);
}

} // namespace xbf
