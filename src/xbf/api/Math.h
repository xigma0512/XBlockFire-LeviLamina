#pragma once

#include "mc/deps/core/math/Vec3.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace xbf::math {

inline Vec3 v3(double x, double y, double z) { return Vec3{(float)x, (float)y, (float)z}; }
inline Vec3 add(Vec3 const& a, Vec3 const& b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec3 sub(Vec3 const& a, Vec3 const& b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline Vec3 scale(Vec3 const& a, double s) { return v3(a.x * s, a.y * s, a.z * s); }
inline Vec3 mul(Vec3 const& a, Vec3 const& b) { return v3(a.x * b.x, a.y * b.y, a.z * b.z); }
inline double dot(Vec3 const& a, Vec3 const& b) { return (double)a.x * b.x + (double)a.y * b.y + (double)a.z * b.z; }
inline Vec3 cross(Vec3 const& a, Vec3 const& b) {
    return v3((double)a.y * b.z - (double)a.z * b.y, (double)a.z * b.x - (double)a.x * b.z, (double)a.x * b.y - (double)a.y * b.x);
}
inline double length(Vec3 const& a) { return std::sqrt(dot(a, a)); }
inline double distance(Vec3 const& a, Vec3 const& b) { return length(sub(a, b)); }
inline Vec3 normalize(Vec3 const& a) {
    double l = length(a);
    return l > 0 ? scale(a, 1.0 / l) : v3(0, 0, 0);
}
inline Vec3 lerp(Vec3 const& a, Vec3 const& b, double t) {
    return v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
}
// Rotations about the world axes (radians), matching @minecraft/math Vector3Builder.rotateX/Y/Z.
inline Vec3 rotateX(Vec3 const& v, double a) {
    double c = std::cos(a), s = std::sin(a);
    return v3(v.x, v.y * c - v.z * s, v.y * s + v.z * c);
}
inline Vec3 rotateY(Vec3 const& v, double a) {
    double c = std::cos(a), s = std::sin(a);
    return v3(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
}
inline Vec3 rotateZ(Vec3 const& v, double a) {
    double c = std::cos(a), s = std::sin(a);
    return v3(v.x * c - v.y * s, v.x * s + v.y * c, v.z);
}

// Uniform double in [0, 1) like Math.random().
inline double random() {
    static std::mt19937_64                 rng{std::random_device{}()};
    static std::uniform_real_distribution<> dist(0.0, 1.0);
    return dist(rng);
}
// JS Math.round (halves round toward +infinity).
inline double jsRound(double v) { return std::floor(v + 0.5); }

} // namespace xbf::math
