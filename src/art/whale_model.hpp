#pragma once
// The Arctic Shore whale (plate 23): a storybook bowhead. Modelled at 1/5 scale so the
// SDF cell and clay detail match the characters; draw it with kWhaleScale.
// Model space: forward +z, up +y, +x = the whale's left. The mesh is skinned along a spine of
// kWhaleJoints joints by each vertex's z (bone k = spine joint k, nose first), so the body bends
// smoothly when the joints follow the dive's curve (world/whale.cpp).
#include "../render/frame.hpp"

namespace wp {

constexpr float kWhaleScale = 5.f;  // ~8.5 m long in the world
constexpr int kWhaleJoints = 10, kWhaleRoot = 4;
constexpr float kWhaleSpine[kWhaleJoints] = {.85f, .62f, .4f, .2f, 0.f, -.2f, -.38f, -.56f, -.72f, -.86f};
// Skin of a model point: spine joints k and k + 1 around its z, and the share f of joint k + 1.
inline void whaleSkin(float z, int& k, float& f) {
    if (z >= kWhaleSpine[0]) { k = 0; f = 0; return; }
    for (k = 0; k < kWhaleJoints - 1; k++)
        if (z >= kWhaleSpine[k + 1]) { f = (kWhaleSpine[k] - z) / (kWhaleSpine[k] - kWhaleSpine[k + 1]); return; }
    k = kWhaleJoints - 2; f = 1;
}
inline V3 whaleBlowhole() { return {0, .228f, .3f}; }
// Points along the flukes' trailing edge (k = 0..1 from the left tip to the right tip).
inline V3 whaleFlukeEdge(float k) {
    float u = k * 2.f - 1.f, ax = std::fabs(u);
    float x = u * .43f;
    // Swept trailing edge with a central V-notch at u = 0
    float notch = .035f * std::exp(-ax * 9.f);
    return {x, .02f, -.85f - .08f * ax + notch};
}

MeshData buildWhale(Style s);

} // namespace wp
