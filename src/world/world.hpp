#pragma once
// World composition: sets (one per photographic plate of the original, rebuilt in
// 3D), lighting/weather, and the choreographed actors -> a renderable FrameDesc.
#include "library.hpp"
#include "props.hpp"
#include "../motion/choreo.hpp"
#include "../show/show.hpp"
#include <memory>
#include <map>

namespace wp {

struct SetEnv {
    SkyDesc sky; FogDesc fog;
    V3 sunDir{-.62f, .68f, .53f}, sunColor{2.3f, 2.2f, 2.4f}, skyAmb{.34f, .40f, .55f}, groundAmb{.36f, .37f, .42f}, rim{.5f, .6f, .8f};
    float climate = 1;       // snowfall factor
    float exposure = 1;
    bool reflections = false; float waterLevel = 0;
    bool highReflections = false; float highWaterLevel = 0; // additional planar reflections enabled on High quality
    float waterGlow = 0;     // self-lit water body (long-exposure milky river at night)
    bool night = false, aurora = false;
    float bloom = 1;         // bloom multiplier (night sets glow more)
    V3 grade{1, 1, 1};       // colour balance multiplier
    float saturation = 1;    // multiplies the style's saturation (photographic plates are graded nearer the photograph)
    BackdropDesc backdrop;   // a photograph for the sky and far scenery (none by default)
};

struct SetInst { const GpuMesh* mesh = nullptr; M4 m; V3 tint{1, 1, 1}; float var = 0; bool shadow = true; };
struct SetFire { V3 pos; float width; };
// A tree nobody should walk through (motion study): its trunk and its bough skirt, as circles. Spruces also record
// their mesh template (spruce(1000 + variant, 10 m)) and placement, so the study can test actors against the real
// trunk and needle surfaces.
struct SetObstacle {
    enum Kind : int { Trunk, Boughs } kind = Trunk; V3 c; float r = 0;
    int variant = -1; float sx = 0, sy = 0;  // largest horizontal and the vertical scale of the 10 m template
    M4 toWorld, toTree;                      // template <-> world
};
// Study only: the set pieces standing in the walking band (0.15-1.5 m: walls, boards, fences, props) as a distance
// field on a 10 cm grid (metres to the nearest occupied cell). Built when gSetStudy is set before a set's first build.
struct SolidField {
    static constexpr float x0 = -70, z0 = -150, cell = .1f; static constexpr int nx = 1400, nz = 1550;
    std::vector<float> dist;
    float at(float x, float z) const {
        int i = int((x - x0) / cell), j = int((z - z0) / cell);
        return dist.empty() || i < 0 || j < 0 || i >= nx || j >= nz ? 1e9f : dist[size_t(j) * nx + size_t(i)];
    }
};
extern bool gSetStudy;
// The spray cloud at the foot of a falls: where the curtain lands (centre of the plunge), the curtain's width
// there, the falls' height, and the way the gorge carries the spray (horizontal, downstream).
struct SetSpray { V3 foot; float width = 10, height = 20; V3 drift{0, 0, 1}; float opacity = 1.f; };
struct SetData {
    std::vector<const GpuMesh*> statChunks; // merged static geometry, in spatial chunks
    std::vector<const GpuMesh*> lampChunks; // its emissive bulbs (M_LAMP / M_BLINKLAMP), drawn without casting shadows
    std::vector<const GpuMesh*> waterChunks; // animated water/ice surface (optional), in spatial chunks
    std::vector<SetInst> inst;
    std::vector<LightOut> lights;
    std::vector<LightOut> highLights;       // extra architectural window-spill, hearth & bounce lights for High quality
    std::vector<V3> chimneys;               // smoke sources
    std::vector<SetFire> fires;             // permanent campfires (canyon)
    std::vector<SetSpray> spray;            // waterfall spray clouds
    SetEnv env;
    V3 actionCenter{0, 0, -12};
    // Overrides for sets nobody walks on (scenery-only plates): a raised, pitched camera and wide shadow
    // cascades. Cards with ground choreography keep the upstream lens.
    float camPitch = 0; V3 camPos{0, 0, 0};
    float quietShadowRadius = 7;                       // near cascade radius when the card has no actors
    V3 shadowFarFocus{0, 0, -55}; float shadowFarRadius = 85;
    // Ground contact (study): the worst |height| under this card's walkers before and after flattening (-1: not measured).
    float treadRawMax = -1, treadFlatMax = -1; int treadCells = 0;
    std::vector<SetObstacle> obstacles;     // for the motion study
    std::unique_ptr<SolidField> solids;     // for the motion study (gSetStudy)
    // Exact terrain snow surface heightfield for flush snow footprints & sled runner tracks.
    static constexpr float gx0 = -48.f, gz0 = -66.f, gCell = .5f;
    static constexpr int gnx = 193, gnz = 137;
    std::vector<float> groundH;
    float sampleGround(float x, float z, V3& outN) const;
};

struct PostcardIn {
    int story = 1, plate = 23; double time = 0; uint32_t seed = 1;
    double bearStart = -1, yetiStart = -1; double evening = 0; uint32_t showKey = 1;
    Style style = Style::Storybook; Quality quality = Quality::Medium; uint32_t frameIndex = 0;
};

class World {
public:
    World(Gpu& g, Library& l);
    ~World();
    // Not thread-safe per World instance (uses lastChoreo); call from the render thread.
    void compose(FrameDesc& f, const PostcardIn& in);
    // Builds the set and every actor mesh the card shows on its clock range [from, to],
    // including bear/yeti call guests. Blocks; thread-safe, meant for a background thread.
    // Returns false if cancelled.
    bool prepare(const PostcardIn& in, double from, double to, const std::atomic<bool>* cancel = nullptr);
    // Composes a foreground 3D actor wipe frame and returns the trailing wipe edge + softness in outEdge/outSoft.
    void composeWipe(FrameDesc& f, Transition id, float progress, float dir, uint32_t seed, Style style, float& outEdgeX, float& outSoft);
    // Prewarms the meshes needed for a foreground 3D actor wipe (thread-safe).
    bool prepareWipe(Transition id, Style style, uint32_t seed, const std::atomic<bool>* cancel = nullptr);
    const SetData& set(int plate, int story, Style s, Quality q = Quality::Medium);
    ChoreoOut lastChoreo;  // for studies
private:
    struct SetSlot { std::once_flag once; std::unique_ptr<SetData> data; };
    struct FootprintState;
    struct SledTrackState;
    Gpu& gpu; Library& lib;
    std::map<std::string, std::shared_ptr<SetSlot>> sets;
    std::mutex setLock;
    std::unique_ptr<FootprintState> footprints;
    std::unique_ptr<SledTrackState> sledTracks;
};

// Weather (shared persistent clock): snow density 0..1 before the plate's climate.
float weatherSnow(double evening, uint32_t showKey);
// Some plates change with the story (frozen Superior, the meadow's snowball court); the others share one set.
inline int setVariant(int plate, int story) {
    return (plate == 20 && story == int(Story::ShoreSkate)) ? 1
         : (plate == 29 && story == int(Story::Snowballs)) ? 2
         : (plate == 26 && story == int(Story::Sled)) ? 3 : 0;
}
// Builds a set (in sets.cpp).
std::unique_ptr<SetData> buildSet(int plate, int story, Style s, Library& lib, Gpu& gpu, bool highDetail = false);

} // namespace wp
