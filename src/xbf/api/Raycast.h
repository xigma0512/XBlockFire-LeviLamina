#pragma once

#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockPos.h"

#include <optional>
#include <string>

class AABB;

namespace xbf {

enum class BlockFace { Down = 0, Up = 1, North = 2, South = 3, West = 4, East = 5 };

// Script BlockRaycastHit.
struct BlockHit {
    BlockPos    block;        // block.location
    BlockFace   face;         // hit face
    Vec3        faceLocation; // hit point relative to the block's min corner
    Vec3        hitPos;       // absolute hit point (= block + faceLocation)
    std::string typeId;       // block type, e.g. "minecraft:stone"
};

struct BlockRayOptions {
    float maxDistance           = 100.0f;
    bool  includeLiquidBlocks   = false;
    bool  includePassableBlocks = false;
};

// dimension.getBlockFromRay(location, direction, options). direction need not be normalized.
std::optional<BlockHit> getBlockFromRay(int dimId, Vec3 const& origin, Vec3 const& direction, BlockRayOptions const& options = {});

// Distance from `origin` to where the ray enters `box`, 0 when it starts inside; `direction` must be normalized.
std::optional<double> rayBox(Vec3 const& origin, Vec3 const& direction, AABB const& box, double maxDistance);

// True if any solid (non-passable, non-liquid) block lies between a and b.
bool isLineBlocked(int dimId, Vec3 const& a, Vec3 const& b);

} // namespace xbf
