#pragma once

#include "mc/deps/core/math/Vec3.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace xbf {

// Pure geometry, apart from Raycast.cpp: the tests use it too, where the world is a fake.

// Distance from `o` to where the ray enters `box`, 0 when it starts inside; the direction `d` must be normalized.
inline std::optional<double> rayBox(Vec3 const& o, Vec3 const& d, AABB const& box, double maxDistance) {
    double tmin = 0.0, tmax = maxDistance; // slab test
    double oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z};
    double mn[3] = {box.min.x, box.min.y, box.min.z}, mx[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(dd[i]) < 1e-9) {
            if (oo[i] < mn[i] || oo[i] > mx[i]) return std::nullopt;
            continue;
        }
        double t1 = (mn[i] - oo[i]) / dd[i], t2 = (mx[i] - oo[i]) / dd[i];
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return std::nullopt;
    }
    return tmin;
}

} // namespace xbf
