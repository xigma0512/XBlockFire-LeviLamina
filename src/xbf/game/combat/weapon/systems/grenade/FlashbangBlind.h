#pragma once

#include "xbf/api/Math.h"

#include "mc/deps/core/math/Vec3.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace xbf::game {

// Angle (degrees) between the view direction and the way to the grenade.
inline double calculateFacingAngleDegrees(Vec3 const& viewDirection, Vec3 const& way) {
    double lengths = math::length(viewDirection) * math::length(way);
    if (lengths <= 0) return 0; // it goes off right in the eyes
    return std::acos(std::clamp(math::dot(viewDirection, way) / lengths, -1.0, 1.0)) * (180.0 / std::numbers::pi);
}

} // namespace xbf::game
