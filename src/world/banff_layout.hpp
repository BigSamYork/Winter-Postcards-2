#pragma once
// Shared deterministic Banff Avenue storefront & doorway layout used by both
// src/world/sets.cpp (plates 11 & 25) and src/motion/choreo.cpp (shoppers & animated swinging doors).
#include <vector>
#include <cstdint>
#include <cmath>

namespace wp {

struct BanffShop {
    int side = -1;       // -1 left side of Banff Ave (faces +x), +1 right side (faces -x)
    int index = 0;       // building slot along that side (0..11)
    int arch = 0;        // 0: Alpine Rundle-stone & half-timber chalet gable, 1: Heritage red-brick & limestone,
                         // 2: Cedar-timber & stone mountain lodge, 3: Heritage clock-gable chalet
    float zFront = 0.f;  // nearer z edge (larger z, closer to camera)
    float width = 7.f;   // facade width along -z (so building spans [zFront - width, zFront])
    float doorZ = 0.f;   // exact world z center of the 1.04 m wide recessed storefront doorway
    int floors = 2;      // 2 or 3 stories
    bool hasDoor = true; // false if clipped too narrow around the cross-street gap
    uint32_t seed = 0;
};

// Returns the deterministic list of Banff Avenue storefronts for Plates 11 & 25.
// streetVanishX / streetZ match lens.ground(611, max(horizon + 8, 405)); crossZ is lens.ground(640, 591).z.
inline std::vector<BanffShop> banffAvenueLayout(float crossZ) {
    // Deterministic hand-curated downtown Banff Avenue cadence (widths 6.4..8.4 m, varied heights & authentic archetypes).
    static const float kWidths[12] = {7.4f, 6.8f, 7.8f, 7.2f, 8.2f, 6.6f, 7.6f, 7.0f, 8.0f, 6.8f, 7.4f, 7.2f};
    static const int kArchL[12]    = {0, 1, 2, 3, 0, 1, 2, 0, 1, 3, 2, 0};
    static const int kArchR[12]    = {1, 0, 3, 2, 1, 0, 1, 2, 3, 0, 1, 2};
    static const int kFloorsL[12]  = {2, 3, 2, 3, 2, 2, 3, 2, 3, 2, 2, 2};
    static const int kFloorsR[12]  = {3, 2, 3, 2, 2, 3, 2, 3, 2, 2, 3, 2};
    static const float kGaps[12]   = {.18f, .24f, .16f, .28f, .18f, .22f, .16f, .24f, .20f, .22f, .18f, .20f};

    std::vector<BanffShop> out;
    const float crossHalf = 2.0f;
    const float nearEnd = crossZ + crossHalf, farEnd = crossZ - crossHalf;

    for (int side = -1; side <= 1; side += 2) {
        float z = -2.2f;
        for (int n = 0; n < 12; n++) {
            float w = kWidths[n];
            int arch = (side < 0) ? kArchL[n] : kArchR[n];
            int fl = (side < 0) ? kFloorsL[n] : kFloorsR[n];
            uint32_t seed = 1100u + uint32_t(n * 4 + (side > 0 ? 1 : 0));

            auto emit = [&](float front, float bw, int sub) {
                BanffShop s;
                s.side = side; s.index = n; s.arch = arch;
                s.zFront = front; s.width = bw; s.floors = fl; s.seed = seed + uint32_t(sub * 100);
                // Place recessed shop doorway cleanly offset toward the front/back third of the storefront (never clipping corners).
                float doorFrac = ((n + (side > 0 ? 1 : 0)) & 1) ? 0.34f : 0.66f;
                s.doorZ = front - bw * doorFrac;
                s.hasDoor = (bw >= 4.2f);
                out.push_back(s);
            };

            if (z - w >= nearEnd || z <= farEnd) {
                emit(z, w, 0);
            } else {
                if (z - nearEnd >= 3.0f) emit(z, z - nearEnd, 0);
                if (farEnd - (z - w) >= 3.0f) emit(farEnd, farEnd - (z - w), 1);
            }
            z -= w + kGaps[n];
        }
    }
    return out;
}

} // namespace wp
