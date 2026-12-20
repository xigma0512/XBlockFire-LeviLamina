#include "xbf/api/Raycast.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Server.h"

#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/phys/AABB.h"
#include "mc/world/phys/HitResult.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace xbf {

const char* faceName(BlockFace face) {
    switch (face) {
    case BlockFace::Down: return "Down";
    case BlockFace::Up: return "Up";
    case BlockFace::North: return "North";
    case BlockFace::South: return "South";
    case BlockFace::West: return "West";
    case BlockFace::East: return "East";
    }
    return "Up";
}

std::optional<BlockHit> getBlockFromRay(int dimId, Vec3 const& origin, Vec3 const& direction, BlockRayOptions const& options) {
    auto* bs = blockSource(dimId);
    if (!bs) return std::nullopt;
    Vec3 dir = math::normalize(direction);
    if (math::length(dir) <= 0) return std::nullopt;
    Vec3 end = math::add(origin, math::scale(dir, options.maxDistance));

    HitResult hit = bs->clip(
        origin,
        end,
        options.includeLiquidBlocks,
        options.includePassableBlocks ? ShapeType::Outline : ShapeType::Collision,
        (int)std::ceil(options.maxDistance) + 1,
        false,
        false,
        nullptr,
        [](BlockSource const&, Block const&, bool) { return true; },
        options.includeLiquidBlocks
    );

    BlockPos   pos;
    Vec3       at;
    uchar      facing = 1;
    if (hit.mType == HitResultType::Tile) {
        pos    = hit.mBlock;
        at     = hit.mPos;
        facing = hit.mFacing;
        if (options.includeLiquidBlocks && hit.mIsHitLiquid && math::distance(origin, hit.mLiquidPos) < math::distance(origin, at)) {
            pos    = hit.mLiquid;
            at     = hit.mLiquidPos;
            facing = hit.mLiquidFacing;
        }
    } else if (options.includeLiquidBlocks && hit.mIsHitLiquid) {
        pos    = hit.mLiquid;
        at     = hit.mLiquidPos;
        facing = hit.mLiquidFacing;
    } else {
        return std::nullopt;
    }
    if (math::distance(origin, at) > options.maxDistance + 1e-3) return std::nullopt;

    BlockHit out;
    out.block        = pos;
    out.face         = static_cast<BlockFace>(std::min<int>(facing, 5));
    out.hitPos       = at;
    out.faceLocation = math::v3(at.x - pos.x, at.y - pos.y, at.z - pos.z);
    out.typeId       = bs->getBlock(pos).getTypeName();
    return out;
}

namespace {
// Slab test. Returns entry distance along a normalized ray, or nullopt.
std::optional<float> rayAabb(Vec3 const& o, Vec3 const& d, AABB const& box, float maxDist) {
    double tmin = 0.0, tmax = maxDist;
    double oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z};
    double mn[3] = {box.min.x, box.min.y, box.min.z}, mx[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(dd[i]) < 1e-9) {
            if (oo[i] < mn[i] || oo[i] > mx[i]) return std::nullopt;
        } else {
            double t1 = (mn[i] - oo[i]) / dd[i];
            double t2 = (mx[i] - oo[i]) / dd[i];
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return std::nullopt;
        }
    }
    return (float)tmin;
}
} // namespace

std::vector<EntityHit> getEntitiesFromRay(int dimId, Vec3 const& origin, Vec3 const& direction, EntityRayOptions const& options) {
    std::vector<EntityHit> hits;
    Vec3                   dir = math::normalize(direction);
    if (math::length(dir) <= 0) return hits;
    for (auto* a : actorsOfType(dimId, options.type)) {
        if (!options.excludeTypes.empty()
            && std::find(options.excludeTypes.begin(), options.excludeTypes.end(), a->getTypeName()) != options.excludeTypes.end())
            continue;
        if (!options.excludeNames.empty()) {
            std::string name = a->isPlayer() ? static_cast<Player*>(a)->getRealName() : a->getNameTag();
            if (std::find(options.excludeNames.begin(), options.excludeNames.end(), name) != options.excludeNames.end()) continue;
        }
        auto t = rayAabb(origin, dir, a->getAABB(), options.maxDistance);
        if (t) hits.push_back({a, *t});
    }
    std::sort(hits.begin(), hits.end(), [](EntityHit const& x, EntityHit const& y) { return x.distance < y.distance; });
    return hits;
}

bool isLineBlocked(int dimId, Vec3 const& a, Vec3 const& b) {
    float dist = (float)math::distance(a, b);
    if (dist <= 1e-4f) return false;
    return getBlockFromRay(dimId, a, math::sub(b, a), BlockRayOptions{.maxDistance = dist}).has_value();
}

} // namespace xbf
