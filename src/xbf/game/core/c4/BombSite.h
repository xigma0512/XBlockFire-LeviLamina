#pragma once

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

// The C4 can be planted here: there is a redstone block somewhere below.
bool isBombSite(int dimension, Vec3 const& feet);

} // namespace xbf::game
