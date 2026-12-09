#pragma once
// The whale's performance on the Arctic Shore (plate 23): it surfaces in the open lead
// behind the bears, blows a V-shaped fountain from its blowholes, sprays twice more while
// cruising, then rolls into a fluke-up dive. Deterministic in the card clock and seed.
#include "../render/frame.hpp"

namespace wp {

struct WhaleCue { bool visible = false; double local = 0; int appearance = 0; };
constexpr double kWhalePeriod = 42.0, kWhaleShow = 15.5;
// Where in its cycle the whale is at card time t.
WhaleCue whaleCue(double t, uint32_t seed);
// Adds the whale (mesh, skin palette) and its water effects to the frame.
void addWhale(FrameDesc& f, const GpuMesh* mesh, double t, uint32_t seed, float waterLevel, bool mini);

} // namespace wp
