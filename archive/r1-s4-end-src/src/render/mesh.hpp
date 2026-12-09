#pragma once
// CPU-side procedural mesh building plus GPU upload. One vertex format is used
// for everything: rigid props, static sets and skinned characters.
#include "../core/math.hpp"
#include <vector>
#include <functional>
#include <cstdint>

struct ID3D11Buffer;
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
    M_FORESTFAR = 36    // distant conifer canopy: dark green speckled with snow (any distance)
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
    void computeBounds();
};

struct GpuMesh {
    ID3D11Buffer* vb = nullptr;
    ID3D11Buffer* ib = nullptr;
    uint32_t count = 0;
    V3 lo{}, hi{};
    void upload(Gpu& gpu, const MeshData& d);
    void release();
};

uint8_t toSrgb8(float linear);

} // namespace wp
