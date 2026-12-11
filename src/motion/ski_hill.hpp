#pragma once
// Winter Postcards 2 (3D): Downhill Skiing scene (Plate 32, Story::SkiHill).
// Shared sloped terrain heightfield skiSlopeY(x, z) ensures the 3D alpine ski slope in sets.cpp and every skier's
// carving skis in choreo.cpp match to the millimeter.
#include "../core/math.hpp"
#include "../core/random.hpp"
#include <cmath>
#include <algorithm>

namespace wp {

// Continuous, visibly sloped alpine ski run descending from upper-left (-x, far z) to lower-right (+x, near z).
// Gentle ~10.5 degree downhill grade with subtle natural alpine roll along the piste.
inline float skiSlopeY(float x, float z) {
    float base = 1.05f - 0.145f * x + 0.082f * (z + 15.f);
    float roll = 0.08f * std::sin(x * 0.15f + z * 0.12f);
    return clamp(base + roll, -5.5f, 18.f);
}

inline V3 skiSlopeNormal(float x, float z) {
    const float eps = 0.15f;
    float hx = (skiSlopeY(x + eps, z) - skiSlopeY(x - eps, z)) / (2.f * eps);
    float hz = (skiSlopeY(x, z + eps) - skiSlopeY(x, z - eps)) / (2.f * eps);
    return normalize(V3{-hx, 1.f, -hz});
}

} // namespace wp
