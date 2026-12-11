#pragma once
// Winter Postcards 2 (3D): Sledding Hill scene (Plate 26, Story::Sled — Item 7.4).
// Shared sloped terrain heightfield sledSlopeY(x, z) ensures the 3D downhill sledding slope in sets.cpp,
// the snow track ribbons in world.cpp, and every sled/rider/walker in choreo.cpp match to the millimeter.
#include "../core/math.hpp"
#include <cmath>
#include <algorithm>

namespace wp {

// Continuous downhill sledding hill descending cleanly from upper-left (-x, far -z) to lower-right (+x, near z),
// matching the exhilarating downhill perspective of the Skiing Hill (skiSlopeY) with a smooth snowy runout at +x.
inline float sledSlopeY(float x, float z) {
    // Smooth transition: steeper upper/mid hill (-18..+5 m), easing slightly toward the right-hand braking runout.
    float runout = smoothstep(3.5f, 11.5f, x);
    float gradeX = mix(-0.148f, -0.055f, runout);
    float base = 0.65f + gradeX * (x + 1.0f) + 0.062f * (-z - 8.5f);
    float roll = 0.05f * std::sin(x * 0.20f + z * 0.14f);
    return clamp(base + roll, -2.2f, 12.0f);
}

inline V3 sledSlopeNormal(float x, float z) {
    const float eps = 0.15f;
    float hx = (sledSlopeY(x + eps, z) - sledSlopeY(x - eps, z)) / (2.f * eps);
    float hz = (sledSlopeY(x, z + eps) - sledSlopeY(x, z - eps)) / (2.f * eps);
    return normalize(V3{-hx, 1.f, -hz});
}

} // namespace wp
