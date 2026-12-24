#pragma once

#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockPos.h"

#include <optional>
#include <vector>

class AABB;

namespace xbf {

enum class BlockFace { Down = 0, Up = 1, North = 2, South = 3, West = 4, East = 5 };

struct BlockHit {
    BlockPos  block;
    BlockFace face;
    Vec3      hitPos;
};

// The first solid block on the ray; `direction` need not be normalized.
std::optional<BlockHit> getBlockFromRay(int dimId, Vec3 const& origin, Vec3 const& direction, float maxDistance);

// Distance from `origin` to where the ray enters `box`, 0 when it starts inside; `direction` must be normalized.
std::optional<double> rayBox(Vec3 const& origin, Vec3 const& direction, AABB const& box, double maxDistance);

// True if any solid (non-passable, non-liquid) block lies between a and b. The last 0.1 blocks before b do not count: b may
// be a grenade that touches the ground or a wall.
bool isLineBlocked(int dimId, Vec3 const& a, Vec3 const& b);

// The solid parts of all blocks between `min` and `max`: a block that is not full has smaller boxes, stairs have several.
[[nodiscard]] std::vector<AABB> solidBoxes(int dimId, Vec3 const& min, Vec3 const& max);

} // namespace xbf
