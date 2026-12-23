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

    HitResult hit = bs->clip(
        origin,
        math::add(origin, math::scale(dir, maxDistance)),
        false, // no liquids
        ShapeType::Collision,
        (int)std::ceil(maxDistance) + 1,
        false,
        false,
        nullptr,
        [](BlockSource const&, Block const&, bool) { return true; },
        false
    );
    if (hit.mType != HitResultType::Tile || math::distance(origin, hit.mPos) > maxDistance + 1e-3) return std::nullopt;
    return BlockHit{hit.mBlock, static_cast<BlockFace>(std::min<int>(hit.mFacing, 5)), hit.mPos};
}

std::optional<double> rayBox(Vec3 const& o, Vec3 const& d, AABB const& box, double maxDistance) {
    double tmin = 0.0, tmax = maxDistance; // slab test
    double oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z};
    double mn[3] = {box.min.x, box.min.y, box.min.z}, mx[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(dd[i]) < 1e-9) {
            if (oo[i] < mn[i] || oo[i] > mx[i]) return std::nullopt;
            continue;
        }
        double t1 = (mn[i] - oo[i]) / dd[i], t2 = (mx[i] - oo[i]) / dd[i];
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return std::nullopt;
    }
    return tmin;
}

bool isLineBlocked(int dimId, Vec3 const& a, Vec3 const& b) {
    float dist = (float)math::distance(a, b);
    if (dist <= 1e-4f) return false;
    return getBlockFromRay(dimId, a, math::sub(b, a), dist).has_value();
}

} // namespace xbf
