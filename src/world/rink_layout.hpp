#pragma once
// Shared deterministic layout for Plate 13 (Ribbon Rink city plaza) so sets.cpp and choreo.cpp
// place the 7 Christmas vendor stalls, stall keepers, customers, spectators, and street walkers
// with exact geometric alignment and zero prop/tree collisions.
#include "../core/math.hpp"
#include <array>

namespace wp {

struct RinkStallSpec {
    float px;
    float depth;
    float yaw;
    uint32_t canopyHex;
    uint32_t seed;
};

inline constexpr std::array<RinkStallSpec, 7> kRinkStalls = {{
    { 255.f, 33.0f,  0.14f, 0xa8322a, 1336u},
    { 425.f, 31.2f,  0.08f, 0xc8502a, 1330u},
    { 555.f, 32.2f,  0.04f, 0x1f5a38, 1331u},
    { 695.f, 31.2f, -0.05f, 0xa8322a, 1332u},
    { 995.f, 30.4f, -0.08f, 0xc8502a, 1333u},
    {1125.f, 31.4f, -0.12f, 0x1f5a38, 1334u},
    {1245.f, 32.4f, -0.16f, 0xa8322a, 1335u},
}};

inline V3 rinkPlazaPos(float px, float depth) {
    // Plate 13 lens focal = 1050 px.
    return {(px - 640.f) * depth / 1050.f, 0.f, -depth};
}

} // namespace wp
