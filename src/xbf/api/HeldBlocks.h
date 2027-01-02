#pragma once

#include "mc/world/level/BlockPos.h"

#include <vector>

// Ladders that ignore the updates of their neighbours, which would drop them: nothing behind them holds them.
namespace xbf::HeldBlocks {

// Replaces the cells of the overworld that are held; empty = none.
void hold(std::vector<BlockPos> cells);

// The position comes first: the hook also runs for other blocks, which must cost next to nothing.
template <class Dimension, class IsLadder>
bool ignoresUpdate(std::vector<BlockPos> const& held, BlockPos const& pos, Dimension&& dimension, IsLadder&& isLadder) {
    for (BlockPos const& cell : held) {
        if (cell.x == pos.x && cell.y == pos.y && cell.z == pos.z) return dimension() == 0 && isLadder();
    }
    return false;
}

} // namespace xbf::HeldBlocks
