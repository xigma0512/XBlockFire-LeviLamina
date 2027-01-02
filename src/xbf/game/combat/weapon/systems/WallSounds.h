#pragma once

#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game::WallSounds {

// A bullet or the knife on a block: quiet, and heard close to the spot only.
void init();
void shutdown();

void bullet(RoomId room, int dimId, Vec3 const& at);
void knife(RoomId room, int dimId, Vec3 const& at);

} // namespace xbf::game::WallSounds
