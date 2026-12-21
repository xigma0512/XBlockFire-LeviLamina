#pragma once

#include "xbf/api/Math.h"

namespace xbf::game {

// systems/bullet/OffsetCaculator.ts
namespace OffsetCalculator {

// Three independent uniform angles (radians) rotating about the world X / Y / Z axes in that order; normalized.
inline Vec3 addRandomOffset(Vec3 const& originalVector, double uncertainty = 0) {
    double offsetX = (math::random() * 2 - 1) * uncertainty;
    double offsetY = (math::random() * 2 - 1) * uncertainty;
    double offsetZ = (math::random() * 2 - 1) * uncertainty;

    Vec3 v = math::rotateX(originalVector, offsetX);
    v      = math::rotateY(v, offsetY);
    v      = math::rotateZ(v, offsetZ);

    return math::normalize(v);
}

} // namespace OffsetCalculator

} // namespace xbf::game
