#pragma once
// Bridge to the original choreography (src/motion/upstream, MIT). Produces the
// same per-frame list of posed actors that the original player composited,
// independent of how they are rendered.
#include "../core/math.hpp"
#include "../render/frame.hpp"
#include <array>
#include <vector>

namespace wp {

enum class ActorGroup : int { Wildlife = 0, Village = 1, Cast = 2, Workshop = 3, Rink = 4, Ladder = 5, Tree = 6 };

struct ActorDraw {
    ActorGroup group = ActorGroup::Cast;
    unsigned model = 0;
    std::array<M4, 17> bones;  // absolute model-space bone transforms (bind -> posed)
    V3 world{}; float yaw = 0, scale = 1, opacity = 1, air = 0;
    bool shadow = true; unsigned member = 0;
    M4 root() const { return M4::translate(world) * M4::rotate(Q::ry(yaw)) * M4::scale({scale, scale, scale}); }
    V3 point(V3 bindPoint, int bone) const { return root().point(bones[size_t(bone)].point(bindPoint)); }
};

struct ChoreoIn {
    int story = 0, plate = 23; double time = 0; uint32_t seed = 0;
    double bearStart = -1, yetiStart = -1; bool backgroundLife = true;
};

struct ChoreoOut {
    Lens lens;
    std::vector<ActorDraw> actors;
    V3 fire{};          // campfire (px, py, scale) or zero
    bool owl = false;
    int guest = 0;      // winter::Guest
    // Glacier extras
    bool glacier = false; float elfClock = 0, elfLampClock = 0; int elfVariant = 0;
    V3 ladderFoot{}, ladderTop{}; bool ladderVisible = false;
    std::vector<V3> yetiStars;   // seated stars (world) on Yeti cards
};

void choreograph(const ChoreoIn& in, ChoreoOut& out);

// Rest joints for a given actor so meshes can be built on the identical skeleton.
const std::array<V3, 19>& bindOf(ActorGroup g, unsigned model);
int bindCount(ActorGroup g);

// Upstream lens (camera) for a card.
Lens upstreamLens(int story, int plate);

} // namespace wp
