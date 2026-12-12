#pragma once
// Everything the renderer needs to draw one postcard frame. Filled by the world
// layer; contains no API objects except mesh handles.
#include "mesh.hpp"
#include <vector>

namespace wp {

enum class Style : int { Storybook = 0, Miniature = 1 };
inline const char* styleName(Style s) { return s == Style::Storybook ? "Storybook 3D" : "Stop-Motion Miniature"; }

enum class Quality : int { Low = 0, Medium = 1, High = 2 };
inline const char* qualityName(Quality q) {
    return q == Quality::Low ? "Low fidelity" : q == Quality::High ? "High fidelity" : "Medium fidelity";
}
inline const char* qualityShort(Quality q) {
    return q == Quality::Low ? "Low" : q == Quality::High ? "High" : "Medium";
}

// Upstream lens model: 1280x600 picture, camera level at eye height, looking -z,
// horizon at a pixel row, focal length in pixels. Optional yaw/pitch extend it.
struct Lens {
    float horizon = 190, focal = 1020, eye = 2.14f;
    V3 pos{0, 0, 0};   // added to (0, eye, 0)
    float yaw = 0, pitch = 0;
    V3 at(float px, float py, float depth) const { return {(px - 640) * depth / focal, eye + (horizon - py) * depth / focal, -depth}; }
    V3 ground(float px, float py) const { V3 p = at(px, py, focal * eye / std::max(py - horizon, 1e-3f)); p.y = 0; return p; }
    V3 project(V3 p) const { return {640 + p.x * focal / (-p.z), horizon + (eye - p.y) * focal / (-p.z), -p.z}; }
};

struct Instance {
    M4 world;
    V3 tint{1, 1, 1};
    float alpha = 1;
    int material = 0;     // used when vertex material is M_INSTANCE
    int boneOffset = -1;  // >=0: skinned with palette at this offset
    float emissive = 0;
    float variation = 0;  // per-instance random for procedural detail
};

struct DrawItem {
    const GpuMesh* mesh = nullptr;
    Instance inst;
    bool shadow = true;
    bool reflect = true;
};

struct PointLight { V3 pos; float radius = 10; V3 color; float flicker = 0; };
constexpr int kMaxLights = 80;  // must match the light arrays in shaders/scene.hlsl
constexpr int kLowLights = 12;
constexpr int kMedLights = 48;

struct Particle { V3 pos; float size = .1f; V3 color{1, 1, 1}; float alpha = 1; int kind = 0; }; // kind: 0 soft, 1 glow (additive), 2 flame, 3 smoke, 4 waterfall spray

struct SkyDesc {
    V3 zenith{.08f, .14f, .32f}, horizon{.55f, .62f, .75f}, groundHaze{.6f, .65f, .7f};
    V3 sunDir{0, .3f, -1}; V3 sunColor{1, .9f, .8f}; float sunSize = .02f, sunGlow = .3f;
    V3 moonDir{0, .5f, -1}; float moon = 0;
    float stars = 0, aurora = 0, clouds = .3f, cloudShade = .5f;
    V3 auroraColor{.2f, 1.f, .5f};
    float meteor = -1;
    V3 meteorStart{-.3f, .55f, -1.f}, meteorEnd{.25f, .38f, -1.f};
    float meteorBright = 1.f, meteorTint = 0.f;
    float milkyWay = 0;   // 0..1 Milky Way band (desert / salt-flat skies)
};

struct FogDesc { V3 color{.6f, .65f, .72f}; float density = .004f; float heightFalloff = .08f; float startDist = 20; };

// A photograph behind the set (render/backdrop.hpp), placed in card pixels: photo pixel (u, v) shows at card pixel
// (x0 + scale u, y0 + scale v) of the 1280 x 600 lens. exposure scales it in the scene's light (1: the photograph's
// own brightness after the plate's exposure and tone-map), tint colours it (night grades), sun draws the set's sun
// disc and glow over it (0..1). id 0: none.
struct BackdropDesc { int id = 0; float x0 = 0, y0 = 0, scale = 1, exposure = 1; V3 tint{1, 1, 1}; float sun = 0;
                     float saturation = 1;   // (night plates: moonlight shows little colour)
                     float focal = 0, horizon = 0; };   // the card's lens (set by World::compose: close-ups turn the lens)

struct PostDesc {
    float exposure = 1, bloom = .06f, vignette = .25f, grain = 0, saturation = 1.05f, contrast = 1.05f;
    V3 lift{0, 0, 0}, gain{1, 1, 1};
    float focusDist = 15, focusRange = 6, dofAmount = 0; // dofAmount px of max blur (tilt-shift)
    float tiltShift = 0;  // 0..1 strength of screen-space band focus
    float weave = 0;      // gate weave amplitude (px)
};

// Transition parameters passed to Renderer::present() -> PS_Blend.
// id == -1 is the 0.8 s S-key style switch (plain smooth dissolve, never stepped on twos).
// id >= 0 are the card-to-card transitions from show/transitions.hpp.
struct TransitionParams {
    int id = -1;
    float progress = 0;       // raw linear [0, 1]
    float seed = 0;           // normalized per-fade seed
    Style style = Style::Storybook;
    Quality quality = Quality::Medium;
    float time = 0;           // continuous clock (seconds)
    float extra[4] = {};      // MatchCut: (uv0.xy, uv1.xy); ActorWipe: (edgeX, dir, soft, sparkle)
    bool hasWipe = false;     // bind wipeTex on t2
};

struct FrameDesc {
    Lens lens;
    Style style = Style::Storybook;
    Quality quality = Quality::Medium;
    double time = 0;        // scene clock (seconds)
    float stepTime = 0;     // time used for stop-motion stepping noise
    float fluidTime = 0;    // continuous unstepped clock (waterfall, ocean waves)
    V3 sunDir{-.6f, .7f, .4f};  // direction toward the key light
    V3 sunColor{2.4f, 2.2f, 2.0f};
    V3 skyAmbient{.35f, .42f, .55f}, groundAmbient{.30f, .30f, .32f};
    V3 rimColor{.6f, .7f, .9f};
    std::vector<PointLight> lights;
    SkyDesc sky; FogDesc fog; PostDesc post; BackdropDesc backdrop;
    std::vector<DrawItem> draws;
    std::vector<M4> bones;  // skin palette (bone world * inverse bind)
    std::vector<Particle> particles;
    float snowfall = 0;     // 0..1 density of falling snow
    float wind = .3f;
    bool reflections = false; float waterLevel = 0;
    V3 shadowFocus{0, 0, -15}; float shadowRadius = 22;  // near cascade
    V3 shadowFarFocus{0, 0, -60}; float shadowFarRadius = 90;
    float flicker = 0;      // practical light flicker 0..1 (miniature)

    void add(const GpuMesh* m, const Instance& i, bool shadow = true) { if (m && m->count) draws.push_back({m, i, shadow, true}); }
};

} // namespace wp
