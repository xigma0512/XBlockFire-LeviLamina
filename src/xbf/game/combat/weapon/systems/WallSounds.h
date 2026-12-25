#pragma once

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game::WallSounds {

// A bullet or the knife on a block: quiet, and heard close to the spot only.
void init();
void shutdown();

void bullet(int dimId, Vec3 const& at);
void knife(int dimId, Vec3 const& at);

} // namespace xbf::game::WallSounds
