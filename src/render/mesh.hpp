#pragma once
// CPU-side procedural mesh building plus GPU upload. One vertex format is used
// for everything: rigid props, static sets and skinned characters.
#include "../core/math.hpp"
#include <vector>
#include <functional>
#include <cstdint>

#ifdef _WIN32
struct ID3D11Buffer;
#endif
namespace wp {
struct Gpu;

// Material ids shared with shaders/scene.hlsl (keep in sync).
enum Mat : uint8_t {
    M_INSTANCE = 0, // use the instance's material
    M_CLOTH = 1, M_KNIT = 2, M_SKIN = 3, M_FUR = 4, M_SNOW = 5, M_ICE = 6, M_WATER = 7,
    M_WOOD = 8, M_BARK = 9, M_NEEDLES = 10, M_STONE = 11, M_BRICK = 12, M_METAL = 13,
    M_GLOSSY = 14, M_EYE = 15, M_LAMP = 16, M_FIRE = 17, M_HAIR = 18, M_LEATHER = 19,
    M_PAINT = 20, M_COTTON = 21, M_WINDOW = 22, M_ROCK = 23, M_FEATHER = 24, M_ANTLER = 25,
    M_GOLD = 26, M_STEEL = 27, M_GLASSORN = 28, M_ROOF = 29, M_FELT = 30,
    M_SANDSTONE = 31,   // layered cliff rock (strata computed from world height in the shader)
    M_SNOWSCRUB = 32,   // snow dusting broken by dark scrub (salt-and-pepper slopes), any distance
    M_SALT = 33,        // salt-flat crust: polygonal plates with raised rims
    M_TUFF = 34,        // Yellowstone canyon rock: vertical weathering streaks, snow held on ledges (shader)
    M_FALLS = 35,       // falling water: white streaks running down (animated)
    M_FORESTFAR = 36,   // distant conifer canopy: dark green speckled with snow (any distance)
    M_SAND = 37,        // sand and desert soil (textured)
    M_PAVING = 38,      // asphalt, sidewalks and paved squares (textured)
    M_CLIFF = 39,       // large rock faces: terrain slopes, sea cliffs (textured, layered ledges)
    M_RIVERBED = 40,    // stones under shallow running water: rippled (procedural), a hint of gravel
    M_PLASTER = 41,     // rendered and painted masonry walls: stucco facades (textured)
    M_HAIRFINE = 42,    // realistic hair (Claudia): strands and an anisotropic highlight along setStrand's direction
    M_SKINFINE = 43,    // realistic skin (Claudia's face): subsurface, pores; the same in both styles
    M_PHOTOTREE = 44,   // a tree cut out of a photograph (textures/trees), on a camera-facing card: object x -.5..5,
                        // y 0..1 is the card; vertex colour red (x 255) is the layer. Alpha-tested (GpuMesh::cutout).
    M_SIGN = 45,        // painted wooden signboard (textures/signs, RCDATA 900+): flow.xy = uv, flow.z * 255 = layer
    M_HORSECOAT = 46,   // horse coat (short directional glossy hair texture, layer 26)
    M_REINDEERFUR = 47, // reindeer winter pelage (coarse clumped fur texture, layer 27)
    M_BLINKLAMP = 48,   // festive Christmas bulb that twinkles, blinks and flashes in the shader
    M_ANIMALHAIR = 49,  // real animal hair (horse mane & tail): anisotropic strand shading along setStrand's direction
    M_SHEEPWOOL = 50,   // dense crimped winter sheep fleece (layer 28)
    M_FLOORWOOD = 51,   // photorealistic wide-plank workshop hardwood floor (layer 29)
    M_WORKSHOPWALL = 52,// hand-troweled rustic cottage workshop plaster wall (layer 30)
    M_BENCHWOOD = 53,   // seasoned oak carpenter workbench & wainscot planks (layer 31)
    M_LIMESTONE = 54,   // dressed cut-limestone ashlar masonry (layer 32)
    M_RUNDLESTONE = 55, // coursed alpine Rundle quarry stone masonry (layer 33)
    M_SLEIGH = 56,      // Victorian lacquered crimson sleigh panel with gold-leaf filigree (layer 34)
    M_GIFTWRAP = 57     // photorealistic festive holiday wrapping paper with gold foil motifs (layer 35)
};

struct Vertex {
    float p[3];
    float n[3];
    uint8_t c[4];  // rgb (sRGB-encoded tint), a = material id
    uint8_t b[4];  // bone indices
    uint8_t w[4];  // bone weights (unorm)
};
static_assert(sizeof(Vertex) == 36, "vertex layout");

struct Paint { V3 color{1, 1, 1}; uint8_t mat = M_INSTANCE; }; // color in linear RGB

// Water data, kept in the bone bytes of static water vertices (water is never skinned; the shader reads it only
// for instances without a bone palette). b[1] is the kind:
//   1 flowing surface: w = velocity x, z (m/s, 128 + 16 v), foam 0..1, depth 0..4 m
//   2 falling curtain: w = across -1..1, drop 0..1 (lip to foot), aeration bias 0..1; b[2] = height (m)
//   3 open ocean waves: w[0] = shore distance (0..25 m), w[1] = floe/ice-edge foam 0..1
// Kind 0 (every other vertex) is still water. Keep in sync with shaders/scene.hlsl (waterData).
void setWaterFlow(Vertex& v, V2 velocity, float foam, float depth);
void setFallsCurtain(Vertex& v, float across, float drop, float aeration, float height);
void setOceanWave(Vertex& v, float shoreDist, float floeFoam);
// Spray-soaked canyon rock (M_TUFF in static sets, kind 0): w[1] = wetness 0..1 (no snow, dark and glossy).
void setRockWet(Vertex& v, float wet);
// Hair strand direction (unit, bind space) for M_HAIRFINE on a vertex rigid to one bone (w[1..3] = 0): kept in the
// unused bone indices b[1..3]; the vertex shader passes them on for skinned instances.
void setStrand(Vertex& v, V3 dir);

struct MeshData {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};

    uint32_t add(V3 p, V3 n, Paint paint, int bone = 0);
    void tri(uint32_t a, uint32_t b, uint32_t c) { i.push_back(a); i.push_back(b); i.push_back(c); }
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { tri(a, b, c); tri(a, c, d); }
    void append(const MeshData& o, const M4& m);

    // Primitives (unit-ish, positioned by m). Normals transformed by inverse-transpose.
    void sphere(const M4& m, Paint p, int seg = 24, int rings = 16);
    void roundBox(const M4& m, V3 half, float r, Paint p, int seg = 4);
    void box(const M4& m, V3 half, Paint p);
    void cylinder(const M4& m, float r0, float r1, float h, Paint p, int seg = 20, bool caps = true);
    void cone(const M4& m, float r, float h, Paint p, int seg = 20) { cylinder(m, r, 0.0005f, h, p, seg, true); }
    void torus(const M4& m, float R, float r, Paint p, int seg = 32, int side = 12);
    // Surface of revolution around +y. profile: (radius, y) bottom to top.
    void lathe(const M4& m, const std::vector<V2>& profile, Paint p, int seg = 24, bool smoothNormals = true);
    // Tube along a polyline with per-point radius.
    void tube(const std::vector<V3>& pts, const std::vector<float>& radius, Paint p, int side = 8);
    // Heightfield grid over [x0,x1]x[z0,z1].
    void grid(float x0, float z0, float x1, float z1, int nx, int nz, const std::function<float(float, float)>& height,
              const std::function<Paint(float, float, float, V3)>& paint);
    // Front-facing painted sign quad in local [-halfW,halfW] x [-halfH,halfH] at z=0, normal +z, transformed by m.
    // Encodes (u, v, layer) for M_SIGN in b[1..3] (skinned actor meshes) or w[0..2] (rigid static meshes).
    void signFace(const M4& m, float halfW, float halfH, uint8_t layer, bool skinned = false, int bone = 0);
    void computeBounds();
};

struct GpuMesh {
#ifdef _WIN32
    ID3D11Buffer* vb = nullptr;
    ID3D11Buffer* ib = nullptr;
#else
    void* vb = nullptr;
    void* ib = nullptr;
#endif
    uint32_t count = 0;
    V3 lo{}, hi{};
    bool cutout = false;   // has alpha-tested pixels (M_PHOTOTREE): the depth pre-pass must run the clip shader
    uint32_t lampCount = 0; // indices in emissive bulb triangles (M_LAMP / M_BLINKLAMP); D3D11 only, for wp-tool bench
    bool reflective = false;     // has ice or water (M_ICE / M_WATER), which samples the planar reflection; D3D11 only
    bool reflectiveHigh = false; // has polished wood or wet street paving (M_FLOORWOOD / M_PAVING) reflected in High quality
    void upload(Gpu& gpu, const MeshData& d);
    void release();
};

uint8_t toSrgb8(float linear);

} // namespace wp
