#pragma once

#include "xbf/api/Math.h"

#include <algorithm>

namespace xbf::game {

// explosion/ExplosionDamage.ts
struct ExplosionDamageOptions {
    double distance;
    double radius;
    double minDamage;
    double maxDamage;
};

inline double calculateExplosionDamage(ExplosionDamageOptions const& options) {
    auto const& [distance, radius, minDamage, maxDamage] = options;
    if (radius <= 0 || distance > radius) return 0;

    double falloff = std::max(0.0, std::min(1.0, distance / radius));
    return math::jsRound(maxDamage - (maxDamage - minDamage) * falloff);
}

} // namespace xbf::game
