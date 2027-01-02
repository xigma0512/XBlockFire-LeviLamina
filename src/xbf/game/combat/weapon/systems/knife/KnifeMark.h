#pragma once

#include "xbf/api/Raycast.h"
#include "xbf/game/util/RoomId.h"

namespace xbf::game::KnifeMark {

// The scratch of a cut on the block it reached. `view`: where the player looks (normalized); `slope`: how steep the cut is as
// the player sees it, in radians, from the lower left to the upper right.
void spawn(RoomId room, int dimId, BlockHit const& hit, Vec3 const& view, double slope);

} // namespace xbf::game::KnifeMark
