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

// What the Glacier elves hang on their fir (docs/spec/elves-sled-depot.md §2.2-2.5). A frame is tree-local and maps
// the piece's own coordinates (x along the piece from 0 to `length`, y up, z out from the boughs) onto the fir.
enum class ElfPieceKind : int { Glass, Strand, Garland };
struct ElfPiece {
    ElfPieceKind kind = ElfPieceKind::Glass;
    int index = 0;        // station (glass, strand) or festoon (garland; elf = index / 9, order = index % 9)
    M4 frame;
    float length = 0;     // strand / garland span when hung
    float commit = 0;     // show clock from which it hangs on the tree
};
// The 10 glass balls, 14 lamp strands and 18 garlands as hung.
const std::vector<ElfPiece>& elfPieces();

// A fir the elves are decorating: the Glacier card's, or the visiting crew's on plates 4, 26 and 29.
struct ElfTree {
    V3 pos; float scale = 1;        // base of the trunk (world)
    float clock = 0;                // work clock: the pieces with commit <= clock are on the tree
    float lampClock = 0;            // live clock for the lamps' twinkle and the light show
    bool lightShow = false;         // the Glacier card: the red/green chase once the star is seated (309.65)
    std::vector<ElfPiece> moving;   // pieces in an elf's hands this frame, with their current frames
};

struct DepotDecor {
    bool active = false;
    float eaveProgress = 0.f;      // 0..1 progressive full-length front roof eave lights & garland
    float leftWinProgress = 0.f;   // 0..1 progressive 4-sided left window perimeter lights
    float doorProgress = 0.f;      // 0..1 progressive doorway perimeter lights
    float rightWinProgress = 0.f;  // 0..1 progressive 4-sided right window perimeter lights
    float lampClock = 0.f;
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
    std::vector<ElfTree> elfTrees;
    std::vector<V3> yetiStars;   // seated stars (world) on Yeti cards
    DepotDecor depotDecor;       // Plate 24 Evergreen Station progressive eave & window perimeter lights
};

void choreograph(const ChoreoIn& in, ChoreoOut& out);

// Foreground 3D actor wipes (Phase J3, docs/spec/transitions.md §4).
enum class WipeKind : int { Claudia = 0, HorseSleigh = 1, SantaSleigh = 2, Deer = 3, Bear = 4, Owl = 5 };
struct WipeChoreo {
    Lens lens;
    std::vector<ActorDraw> actors;
    float wipeEdgeX = 0.5f;   // normalized screen-space X of the trailing wipe boundary
    float softness = 0.085f;  // wipe boundary feather width
};
// Stages the foreground actor at progress t in [0, 1] (3.2 s window), moving in direction dir (+1 L->R, -1 R->L).
void choreographWipe(WipeKind kind, float t, float dir, uint32_t seed, WipeChoreo& out);

// Rest joints for a given actor so meshes can be built on the identical skeleton.
const std::array<V3, 19>& bindOf(ActorGroup g, unsigned model);
int bindCount(ActorGroup g);

// Upstream lens (camera) for a card.
Lens upstreamLens(int story, int plate);

} // namespace wp
