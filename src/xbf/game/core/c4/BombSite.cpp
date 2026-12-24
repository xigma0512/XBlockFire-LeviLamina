#include "xbf/game/core/c4/BombSite.h"

#include "xbf/api/Server.h"

#include "mc/world/level/BlockPos.h"

#include <cmath>

namespace xbf::game {

bool isBombSite(int dimension, Vec3 const& feet) {
    int x = (int)std::floor(feet.x), z = (int)std::floor(feet.z);
    for (double y = feet.y; y >= 0; y--)
        if (blockTypeAt(dimension, BlockPos{x, (int)std::floor(y), z}) == "minecraft:redstone_block") return true;
    return false;
}

} // namespace xbf::game
