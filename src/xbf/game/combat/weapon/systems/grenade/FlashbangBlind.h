#pragma once

#include "mc/deps/core/math/Vec3.h"

#include <algorithm>
#include <cmath>

namespace xbf::game {

// systems/grenade/FlashbangBlind.ts: horizontal angle (degrees) between the view direction and the vector to the
// grenade. Pitch is ignored; returns 180 when either vector has no horizontal component.
inline double calculateFacingAngleDegrees(Vec3 const& viewDirection, Vec3 const& connectVector) {
    double vx = viewDirection.x, vz = viewDirection.z;
    double cx = connectVector.x, cz = connectVector.z;

    double denominator = std::sqrt(vx * vx + vz * vz) * std::sqrt(cx * cx + cz * cz);
    if (denominator <= 0) return 180;

    double cosine = std::min(std::max((vx * cx + vz * cz) / denominator, -1.0), 1.0);
    return std::acos(cosine) * (180.0 / 3.14159265358979323846);
}

} // namespace xbf::game
