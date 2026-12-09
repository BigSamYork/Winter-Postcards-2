#pragma once
// The Arctic Shore whale (plate 23): a storybook bowhead. Modelled at 1/5 scale so the
// SDF cell and clay detail match the characters; draw it with kWhaleScale.
// Model space: forward +z, up +y, +x = the whale's left. Bones: 0 body and head,
// 1 tail stock, 2 tail stock end, 3 flukes.
#include "../render/frame.hpp"

namespace wp {

constexpr float kWhaleScale = 5.f;  // ~8.5 m long in the world
inline V3 whaleJoint(int bone) {
    switch (bone) { case 1: return {0, .01f, -.3f}; case 2: return {0, .02f, -.56f}; case 3: return {0, .02f, -.72f}; default: return {}; }
}
inline V3 whaleBlowhole() { return {0, .228f, .3f}; }
// Points along the flukes' trailing edge (k = 0..1 from the left tip to the right tip).
inline V3 whaleFlukeEdge(float k) { float x = (k * 2 - 1) * .34f; return {x, .02f, -.86f + .1f * std::fabs(x) / .34f}; }

MeshData buildWhale(Style s);

} // namespace wp
