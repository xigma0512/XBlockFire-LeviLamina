#include "xbf/api/HeldBlocks.h"

#include "ll/api/memory/Hook.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/LadderBlock.h"
#include "mc/world/level/dimension/Dimension.h"

#include <utility>

namespace xbf::HeldBlocks {

namespace {
std::vector<BlockPos> gHeld; // a handful: looked through one by one
} // namespace

void hold(std::vector<BlockPos> cells) { gHeld = std::move(cells); }

} // namespace xbf::HeldBlocks

// MCFOLD: blocks of other types may share the address and run through here; the ladder check makes that harmless.
LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfHeldLadderHook,
    HookPriority::Normal,
    LadderBlock,
    &LadderBlock::$neighborChanged,
    void,
    BlockSource&    region,
    BlockPos const& pos,
    BlockPos const& neighborPos
) {
    using namespace xbf::HeldBlocks;
    if (ignoresUpdate(
            gHeld,
            pos,
            [&] { return (int)region.getDimensionId(); },
            [&] { return region.getBlock(pos).getTypeName() == "minecraft:ladder"; }
        )) {
        return;
    }
    origin(region, pos, neighborPos);
}
