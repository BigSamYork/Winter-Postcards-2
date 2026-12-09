// The 30 photographic plates of the original, rebuilt as 3D sets. Landmarks are
// anchored with the original lens (lens.ground(px,py)), so choreography that was
// staged against a photograph lands on the right spot of the new set.
#include "world.hpp"
#include "../core/random.hpp"
#include <algorithm>

namespace wp {

namespace {
const V3 SNOW{.93f, .95f, .98f};
Paint P(V3 c, uint8_t m) { return {c, m}; }

float spruceTop(Style s) { return s == Style::Storybook ? 1.08f : 1.046f; }

struct Kit {
    Style s; Library& lib; Lens lens; int plate;
    MeshData stat; std::vector<SetInst> inst; std::vector<LightOut> lights;
    Kit(Style st, Library& l, Lens ln, int p) : s(st), lib(l), lens(ln), plate(p) {}
    V3 G(float px, float py) const { return lens.ground(px, py); }

    const GpuMesh* spruceMesh(int v, int lit = 0, float snow = .75f) {
        std::string key = "spruce" + std::to_string(v) + (lit ? "L" + std::to_string(lit) : "") + std::to_string(int(snow * 10));
        return lib.mesh(key, s, [v, lit, snow](Style st) { return spruce(st, 1000u + uint32_t(v), 10.f, snow, 0, lit); });
    }
    void tree(V3 p, float h, uint32_t seed, float snow = .75f, int lit = 0, V3 tint = {1, 1, 1}, float wide = 1) {
        SetInst i; i.mesh = spruceMesh(int(seed % 6), lit, snow); float k = h / 10.f;
        i.m = M4::trs(p, Q::ry(hash01(seed) * TAU), {k * wide, k * hashRange(seed + 1, .92f, 1.08f), k * wide}); i.tint = tint; i.var = hash01(seed + 7);
        inst.push_back(i);
        if (lit) for (int n = 0; n < 4; n++) {
            float a = n * 1.57f + hash01(seed) * 3; float y = h * (.25f + n * .17f);
            V3 lc = lit == 2 ? V3{1.f, .7f, .8f} : V3{1.3f, .7f, .3f};
            lights.push_back({p + V3{std::cos(a) * h * .25f * wide, y, std::sin(a) * h * .25f * wide}, lc * .4f, h * 1.4f, .3f});
        }
    }
    // A golden-lit spruce standing at photograph pixel (px, base py) whose top reaches row topPy.
    void litSpruce(float px, float py, float topPy, uint32_t seed, float wide = 1.25f, float snow = .3f, int mode = 1) {
        V3 p = G(px, py); float depth = -p.z;
        float height = lens.eye + (lens.horizon - topPy) * depth / lens.focal;
        tree(p, height / spruceTop(s), seed, snow, mode, {1, 1, 1}, wide);
    }
    // Photo tree: a young fir whose leader tip is at .99 * height (the Yeti seats stars there).
    void photoTree(float px, float py, float h, uint32_t seed, int lit = 0) {
        tree(G(px, py), .99f * h / spruceTop(s), seed, .8f, lit);
    }
    void forest(float x0, float x1, float z0, float z1, int n, float h0, float h1, uint32_t seed, std::function<bool(V3)> keep = nullptr, std::function<float(float, float)> ground = nullptr) {
        Rng r(seed);
        for (int k = 0; k < n * 3 && n > 0; k++) {
            V3 p{r.range(x0, x1), 0, r.range(z0, z1)};
            if (keep && !keep(p)) continue;
            if (ground) p.y = ground(p.x, p.z);
            float d = -p.z; float h = r.range(h0, h1) * (1 + d * .002f);
            tree(p, h, seed * 131u + uint32_t(k), r.range(.55f, .9f) * forestSnow, false, forestTint * r.range(.85f, 1.1f));
            if (--n <= 0) break;
        }
    }
    float forestSnow = 1; V3 forestTint{1, 1, 1};
    // True when a tree at p would not cover the middle of the picture (near trees only at the frame edges).
    bool clearView(V3 p, float nearDepth, float lo = 230, float hi = 1050) const {
        if (-p.z > nearDepth) return true;
        float px = 640 + p.x * lens.focal / std::max(-p.z, .1f); return px < lo || px > hi;
    }  // night sets: dark, lightly snowed backdrop forests
    void add(const MeshData& m, const M4& t = {}) { stat.append(m, t); }
    // Snow ground: a dense near grid and a coarse far grid.
    void terrain(std::function<float(float, float)> h, std::function<Paint(float, float, float, V3)> paint = nullptr,
                 float nearX = 60, float nearZ = 90, float farX = 900, float farZ = 2600) {
        auto pp = paint ? paint : [](float, float, float, V3) { return Paint{SNOW, M_SNOW}; };
        stat.grid(-nearX, -nearZ, nearX, 3, 120, 93, h, pp);
        stat.grid(-farX, -farZ, farX, -nearZ + 1, 90, 70, h, pp);
    }
    void mountains(float zNear, float zFar, float peak, uint32_t seed, float x = 2600) {
        stat.append(mountainRange(s, seed, -x, x, -zNear, -zFar, peak, peak * .45f, 220, 50), M4{});
    }
};

// Lighting classes from the original sceneLighting().
void envCool(SetEnv& e) {
    e.sunDir = {-.62f, .68f, .53f}; e.sunColor = V3{1.04f, .99f, 1.16f} * .94f * 2.6f;
    e.skyAmb = V3{.40f, .46f, .62f} * .93f; e.groundAmb = V3{.42f, .44f, .52f} * .9f; e.rim = {.55f, .65f, .85f};
    e.sky.zenith = {.16f, .27f, .5f}; e.sky.horizon = {.66f, .72f, .82f}; e.sky.groundHaze = {.72f, .76f, .84f};
    e.sky.sunDir = normalize({-.62f, .5f, -.6f}); e.sky.sunColor = {1.2f, 1.1f, 1.f}; e.sky.sunGlow = .15f; e.sky.sunSize = 0; e.sky.clouds = .45f; e.sky.cloudShade = .4f;
    e.fog = {{.7f, .74f, .82f}, .0045f, .02f, 25};
}
void envSun(SetEnv& e) {
    e.sunDir = {-.72f, .54f, .48f}; e.sunColor = V3{1.04f, .93f, .79f} * 1.1f * 2.9f;
    e.skyAmb = {.36f, .46f, .66f}; e.groundAmb = {.5f, .5f, .54f}; e.rim = {.7f, .65f, .6f};
    e.sky.zenith = {.1f, .26f, .62f}; e.sky.horizon = {.62f, .74f, .9f}; e.sky.groundHaze = {.78f, .82f, .9f};
    e.sky.sunDir = normalize({-.72f, .44f, -.4f}); e.sky.sunColor = {1.6f, 1.4f, 1.1f}; e.sky.sunGlow = .35f; e.sky.sunSize = 0; e.sky.clouds = .3f; e.sky.cloudShade = .2f;
    e.fog = {{.74f, .8f, .9f}, .0035f, .02f, 30};
}
// Night presets: a dim moon key so the practical lights (lit trees, windows, lamps, fires) carry the picture.
void envWarmNight(SetEnv& e) {  // warm-lit night streets, doorways and lit-tree clearings
    e.sunDir = normalize({-.5f, .65f, .55f}); e.sunColor = V3{.55f, .62f, .85f} * .3f;
    e.skyAmb = {.045f, .055f, .1f}; e.groundAmb = {.06f, .05f, .055f}; e.rim = {.45f, .45f, .65f};
    e.sky.zenith = {.004f, .008f, .026f}; e.sky.horizon = {.035f, .04f, .08f}; e.sky.groundHaze = {.035f, .035f, .06f};
    e.sky.sunDir = {0, -1, 0}; e.sky.sunColor = {0, 0, 0}; e.sky.stars = .6f; e.sky.moon = 0; e.sky.moonDir = normalize({.45f, .42f, -1});
    e.sky.clouds = .1f; e.sky.cloudShade = .95f;
    e.fog = {{.03f, .032f, .055f}, .004f, .03f, 25}; e.night = true; e.bloom = 1.6f; e.exposure = 1.45f;
}
void envBlueNight(SetEnv& e) {  // moonlit snow / aurora nights
    e.sunDir = normalize({-.5f, .62f, .6f}); e.sunColor = V3{.55f, .68f, 1.0f} * .45f;
    e.skyAmb = {.06f, .08f, .16f}; e.groundAmb = {.06f, .075f, .13f}; e.rim = {.4f, .55f, .9f};
    e.sky.zenith = {.004f, .01f, .035f}; e.sky.horizon = {.03f, .05f, .11f}; e.sky.groundHaze = {.04f, .06f, .12f};
    e.sky.sunDir = {0, -1, 0}; e.sky.sunColor = {0, 0, 0}; e.sky.stars = 1; e.sky.moon = 1; e.sky.moonDir = normalize({-.5f, .5f, -1});
    e.sky.clouds = .1f; e.sky.cloudShade = .9f; e.sky.auroraColor = {.1f, 1.f, .45f};
    e.fog = {{.035f, .05f, .1f}, .004f, .02f, 25}; e.night = true; e.bloom = 1.6f; e.exposure = 1.5f;
}
void envCanyonNight(SetEnv& e) {  // black desert sky; walls in faint moonlight, the beach lit by the tree and the fire
    e.sunDir = normalize({-.45f, .7f, .55f}); e.sunColor = V3{.62f, .58f, .72f} * .5f;
    e.skyAmb = {.05f, .05f, .075f}; e.groundAmb = {.06f, .045f, .045f}; e.rim = {.35f, .3f, .4f};
    e.sky.zenith = {0, 0, .002f}; e.sky.horizon = {.008f, .007f, .01f}; e.sky.groundHaze = {.012f, .01f, .012f};
    e.sky.sunDir = {0, -1, 0}; e.sky.sunColor = {0, 0, 0}; e.sky.stars = .12f; e.sky.moon = 0;
    e.sky.clouds = 0; e.sky.cloudShade = 1;
    e.fog = {{.02f, .016f, .02f}, .00045f, .002f, 60}; e.night = true; e.bloom = 1.6f; e.exposure = 1.45f;
}
void envFrostDusk(SetEnv& e) {  // blue hour over frosted forest: low warm glow behind, blue snow, warm windows
    e.sunDir = normalize({-.55f, .14f, -.8f}); e.sunColor = V3{1.4f, .85f, .55f} * .7f;
    e.skyAmb = {.24f, .32f, .55f}; e.groundAmb = {.2f, .25f, .4f}; e.rim = {1.f, .7f, .5f};
    e.sky.zenith = {.08f, .16f, .38f}; e.sky.horizon = {.8f, .66f, .6f}; e.sky.groundHaze = {.45f, .52f, .7f};
    e.sky.sunDir = normalize({-.5f, .02f, -1}); e.sky.sunColor = {1.4f, .8f, .5f}; e.sky.sunGlow = .4f; e.sky.sunSize = 0; e.sky.stars = .1f;
    e.sky.clouds = .2f; e.sky.cloudShade = .5f;
    e.fog = {{.42f, .48f, .65f}, .0028f, .02f, 40}; e.exposure = 1.15f; e.bloom = 1.3f;
}
void envBlueHour(SetEnv& e) {
    e.sunDir = {-.55f, .45f, .6f}; e.sunColor = V3{.9f, .85f, 1.05f} * 1.2f;
    e.skyAmb = {.28f, .34f, .55f}; e.groundAmb = {.26f, .28f, .4f}; e.rim = {.6f, .6f, .9f};
    e.sky.zenith = {.04f, .07f, .2f}; e.sky.horizon = {.42f, .38f, .55f}; e.sky.groundHaze = {.36f, .36f, .5f};
    e.sky.sunDir = normalize({.3f, -.02f, -1}); e.sky.sunColor = {1.2f, .6f, .4f}; e.sky.sunGlow = .4f; e.sky.stars = .25f;
    e.sky.clouds = .3f; e.sky.cloudShade = .6f;
    e.fog = {{.34f, .34f, .48f}, .005f, .02f, 25}; e.exposure = 1.15f;
}

// Common height fields.
float rolling(float x, float z, uint32_t seed, float amp = .25f) {
    float nearK = smoothstep(4, 30, -z);
    return amp * fbm2(x * .06f, z * .06f, 4, seed) * nearK + std::max(0.f, -z - 120) * .02f * (1 + fbm2(x * .004f, z * .004f, 3, seed + 9));
}
Paint snowPaint(float, float, float, V3 n) { return n.y < .55f ? Paint{rgb(0x6a6662), M_ROCK} : Paint{SNOW, M_SNOW}; }

// Distance in xz to a polyline; side > 0 when the point lies to the left of the travel direction.
float polyDist(const std::vector<V2>& pl, float x, float z, float* side = nullptr) {
    float best = 1e9f, sd = 0;
    for (size_t i = 0; i + 1 < pl.size(); i++) {
        V2 a = pl[i], b = pl[i + 1]; float dx = b.x - a.x, dz = b.y - a.y, l2 = dx * dx + dz * dz;
        float t = clamp(((x - a.x) * dx + (z - a.y) * dz) / std::max(l2, 1e-6f), 0.f, 1.f);
        float px = a.x + dx * t - x, pz = a.y + dz * t - z, d = std::sqrt(px * px + pz * pz);
        if (d < best) { best = d; sd = dx * (z - a.y) - dz * (x - a.x); }
    }
    if (side) *side = sd;
    return best;
}
// Terraced cliff profile: steep risers and flat treads (ledges that hold snow).
float terrace(float h, float step) { float t = h / step; return step * (std::floor(t) + smoothstep(0.f, .45f, t - std::floor(t))); }

// A log cabin (front faces +z), optionally with porch light.
void cabin(Kit& k, V3 at, float yaw, float w, float d, uint32_t seed, bool lit = true, bool outline = false) {
    BuildingOpts o; o.w = w; o.d = d; o.h = 2.6f; o.logs = true; o.wall = rgb(0x6a4a32); o.roof = rgb(0x3a2e28); o.seed = seed; o.lit = lit; o.door = rgb(0x4a2e1e); o.outline = outline;
    M4 t = M4::trs(at, Q::ry(yaw)); k.add(building(k.s, o, &k.lights, &t), t);
}
} // namespace

std::unique_ptr<SetData> buildSet(int plate, int story, Style s, Library& lib, Gpu& gpu) {
    auto out = std::make_unique<SetData>();
    Lens lens = upstreamLens(story, plate);
    Kit k(s, lib, lens, plate);
    SetEnv& e = out->env;
    const bool mini = s == Style::Miniature;
    MeshData water;
    out->actionCenter = lens.ground(640, std::min(599.f, lens.horizon + 220));

    switch (plate) {
    // ------------------------------------------------------------------ 23 Arctic Shore
    case 23: {
        e.sunDir = {.84f, .46f, -.55f}; e.sunColor = V3{1.04f, .82f, .66f} * 2.9f;
        e.skyAmb = {.36f, .42f, .62f}; e.groundAmb = {.44f, .42f, .5f}; e.rim = {1.4f, 1.f, .8f};
        // As the photograph: blue-grey sky above a peach-pink horizon, the sun ~9 degrees up on the right,
        // and calm water that mirrors the lilac sky (not the orange of a sunset).
        e.sky.zenith = {.07f, .12f, .28f}; e.sky.horizon = {.92f, .7f, .64f}; e.sky.groundHaze = {.8f, .7f, .72f};
        e.sky.sunDir = normalize({.345f, .16f, -1}); e.sky.sunColor = {2.6f, 1.7f, 1.2f}; e.sky.sunSize = .9f; e.sky.sunGlow = .55f; e.sky.clouds = .15f; e.sky.cloudShade = .5f;
        e.fog = {{.8f, .7f, .72f}, .0028f, .015f, 30}; e.exposure = .9f;
        e.reflections = true; e.waterLevel = -.24f;
        // Near snow bank (sastrugi) where the bears walk, ending in a wet rim above the open lead.
        auto bankEdge = [](float x) { return -11.2f - 1.2f * std::sin(x * .21f) - .6f * std::sin(x * .53f + 1.f); };
        k.stat.grid(-40, -16, 40, 3, 120, 76, [&](float x, float z) {
            float edge = bankEdge(x);
            float sastrugi = .07f * std::sin(x * 1.1f + z * .35f + 2 * noise2(x * .3f, z * .3f, 3)) * smoothstep(-3, -6, z);
            float base = .06f * fbm2(x * .2f, z * .2f, 3, 5) + sastrugi;
            float drop = smoothstep(edge + .9f, edge - .4f, z);
            return mix(base, -.5f, drop);
        }, [&](float x, float y, float z, V3 n) {
            float edge = bankEdge(x);
            if (z < edge + .25f && z > edge - .7f) return Paint{rgb(0x8fb4c4), M_ICE};  // wet rim
            return n.y < .6f ? Paint{rgb(0xb8d4e4), M_ICE} : Paint{SNOW, M_SNOW};
        });
        // Open lead (dark water) and floes beyond.
        water.grid(-400, -60, 400, -8, 40, 26, [](float, float) { return -.24f; }, [](float, float, float, V3) { return Paint{rgb(0x0c1a26), M_WATER}; });
        Rng r(23);
        for (int n = 0; n < 55; n++) {
            float z = -mix(24.f, 60.f, r.uni()), x = r.range(-90, 90), R = r.range(2.5f, 9.f);
            // Keep the open lead clear in view: the whale surfaces between z -23 and -18.
            if (z + R > -24.f && std::fabs(x) - R < 18.f) continue;
            k.add(iceFloe(s, 230u + uint32_t(n), R, .35f), M4::trs({x, -.3f, z}, Q::ry(r.range(0, 6))));
        }
        // Pack ice to the horizon with pressure ridges.
        k.stat.grid(-900, -2600, 900, -58, 120, 90, [](float x, float z) {
            float ridge = std::pow(1 - std::fabs(noise2(x * .02f, z * .015f, 77)), 6.f) * 1.2f;
            return -.1f + ridge + .2f * fbm2(x * .05f, z * .05f, 3, 7);
        }, [](float, float, float, V3 n) { return n.y < .75f ? Paint{rgb(0x9cc0d4), M_ICE} : Paint{SNOW * .97f, M_SNOW}; });
        out->actionCenter = lens.ground(640, 494);
        break;
    }
    // ------------------------------------------------------------------ 13 Ribbon Rink (city Christmas rink at night)
    // As the photograph: glossy lilac ice to white boards ~17 m out; behind them a plaza of string-lit bare
    // trees, a big multicolour tree, glowing market huts, two white lamps, catenaries of warm bulbs and dark
    // facades with lit windows. The skaters' ellipse (centre z -9.4) lies well inside the ice.
    case 13: {
        envWarmNight(e); e.exposure = 1.45f; e.climate = .5f;
        e.sky.zenith = {.003f, .006f, .02f}; e.sky.horizon = {.03f, .025f, .05f}; e.sky.groundHaze = {.04f, .03f, .05f}; e.sky.stars = .1f;
        e.skyAmb = {.07f, .06f, .12f}; e.groundAmb = {.09f, .07f, .1f};
        e.reflections = true; e.waterLevel = 0;
        const float back = -16.9f, halfW = 15.f, corner = 4.f;
        // Inside test for the rounded-rectangle rink (open toward the camera).
        auto inRink = [=](float x, float z) {
            float qx = std::fabs(x) - (halfW - corner), qz = (back + corner) - z;
            float ox = std::max(qx, 0.f), oz = std::max(qz, 0.f);
            return std::sqrt(ox * ox + oz * oz) < corner && std::fabs(x) < halfW + 2;
        };
        k.terrain([](float x, float z) { return .02f * fbm2(x * .2f, z * .2f, 2, 13) * smoothstep(17, 20, -z); },
                  [](float x, float, float z, V3) { return noise2(x * .3f, z * .3f, 14) > .2f ? Paint{SNOW * .85f, M_SNOW} : Paint{rgb(0x4a4448), M_STONE}; });
        water.grid(-halfW - 2, back - .5f, halfW + 2, 4, 120, 70, [](float, float) { return .01f; }, [=](float x, float z, float, V3) {
            return inRink(x, z) ? Paint{rgb(0xc4bcec), M_ICE} : Paint{rgb(0x4a4448), M_STONE};
        });
        // Boards: white panels on blue posts with a top rail, along the back and round the corners.
        {
            std::vector<V3> line;
            for (int q = 0; q <= 8; q++) { float a = PI * .5f * q / 8; line.push_back({-(halfW - corner) - std::sin(a) * corner, 0, back + corner - std::cos(a) * corner}); }
            std::reverse(line.begin(), line.end());
            for (int q = 0; q < 6; q++) line.insert(line.begin(), {-halfW, 0, back + corner + 3.f * (q + 1)});
            std::vector<V3> right; for (auto it = line.rbegin(); it != line.rend(); ++it) right.push_back({-it->x, 0, it->z});
            line.push_back({0, 0, back});
            line.insert(line.end(), right.begin(), right.end());
            MeshData bd;
            for (size_t q = 0; q + 1 < line.size(); q++) {
                V3 a = line[q], b = line[q + 1]; float L = length(b - a); if (L < .05f) continue;
                V3 m = (a + b) * .5f; float yawq = std::atan2(b.x - a.x, b.z - a.z) - PI / 2;
                int panels = std::max(1, int(L / 2.f));
                for (int pnl = 0; pnl < panels; pnl++) {
                    V3 c = mix(a, b, (pnl + .5f) / panels); float pl = L / panels;
                    M4 t = M4::trs(c, Q::ry(yawq));
                    bd.box(t * M4::translate({0, .14f, 0}), {pl / 2, .14f, .04f}, P(rgb(0xd8dce8), M_PAINT));
                    bd.box(t * M4::translate({0, .62f, 0}), {pl / 2 - .03f, .34f, .02f}, P(rgb(0xc4ccd8), M_GLOSSY));
                    bd.box(t * M4::translate({pl / 2, .52f, 0}), {.04f, .52f, .05f}, P(rgb(0x5a6a98), M_METAL));
                }
                bd.box(M4::trs(m + V3{0, 1.03f, 0}, Q::ry(yawq)), {L / 2, .035f, .06f}, P(rgb(0xe8eaf0), M_PAINT));
            }
            k.add(bd);
        }
        Rng r(13);
        // String-lit bare trees and the big multicolour tree in the plaza.
        auto plaza = [&](float px, float depth) { V3 p = lens.at(px, 0, depth); return V3{p.x, 0, -depth}; };
        const float bare[][3] = {{140, 26, 11}, {640, 30, 12}, {1230, 25, 11.5f}, {40, 34, 9}, {420, 36, 8}, {1080, 38, 9}};
        for (int n = 0; n < 6; n++) {
            V3 p = plaza(bare[n][0], bare[n][1]);
            k.add(bareTree(s, 1300u + uint32_t(n), bare[n][2], 0, true), M4::trs(p, Q::ry(r.range(0, TAU))));
            k.lights.push_back({p + V3{0, bare[n][2] * .45f, 1.5f}, V3{1.5f, .95f, .45f} * .9f, bare[n][2] * 1.3f, .05f});
        }
        {
            V3 p = plaza(845, 27); M4 t = M4::translate(p);
            k.add(grandTreeColour(s, 1310, 9.5f, &k.lights, &t), t);
        }
        // Catenaries of warm bulbs between the trees.
        for (int n = 0; n < 7; n++) {
            float x0 = r.range(-22, 16), z0 = -r.range(22, 34);
            V3 a{x0, r.range(4.5f, 6.5f), z0}, b{x0 + r.range(6, 12), r.range(4.5f, 6.5f), z0 - r.range(-3, 3)};
            k.add(stringLights(s, {a, b}, 60, 1320u + uint32_t(n), &k.lights, .9f, true), M4{});
        }
        // Market huts glowing under the trees.
        const float huts[][2] = {{430, 31}, {560, 32}, {690, 31}, {1000, 30}, {1130, 31}, {1250, 32}, {260, 33}};
        for (int n = 0; n < 7; n++) {
            V3 p = plaza(huts[n][0], huts[n][1]); M4 t = M4::trs(p, Q::ry(r.range(-.2f, .2f)));
            k.add(marketStall(s, n % 2 ? rgb(0xc8502a) : rgb(0xa8322a), 1330u + uint32_t(n), &k.lights, &t), t);
        }
        // Two white plaza lamps.
        { V3 p = plaza(345, 24); M4 t = M4::translate(p); k.add(lamppost(s, 3.6f, &k.lights, &t, {1.5f, 1.45f, 1.35f}), t); }
        { V3 p = plaza(800, 22); M4 t = M4::translate(p); k.add(lamppost(s, 3.3f, &k.lights, &t, {1.5f, 1.45f, 1.35f}), t); }
        // Dark city facades with lit windows close the plaza.
        for (int n = 0; n < 9; n++) {
            BuildingOpts o; o.w = r.range(10, 16); o.d = 12; o.h = 3.2f; o.floors = 4 + r.below(3); o.brick = r.uni() < .6f;
            o.wall = rgb(n % 2 ? 0x4a3a34 : 0x5a4a40); o.wallMat = M_STONE; o.flatRoof = true; o.chimney = false; o.wreath = false; o.seed = 1340u + uint32_t(n);
            M4 t = M4::translate({-60.f + n * 14.f + r.range(-2, 2), 0, -48 - r.range(0, 8)}); k.add(building(s, o, nullptr, &t), t);
        }
        for (auto& l : k.lights) l.color = l.color * 1.3f;
        out->actionCenter = {0, 0, -9.4f};
        break;
    }
    // ------------------------------------------------------------------ 30 Lantern Pond
    case 30: {
        envFrostDusk(e); e.reflections = true; e.waterLevel = 0;
        V3 home = lens.at(680, lens.horizon + 4, 70);
        const float hy = home.y, hz = home.z;
        auto H = [hy, hz](float x, float z) {
            float dx = (x + .1f) / 5.2f, dz = (z + 7.6f) / 2.6f; float r = std::sqrt(dx * dx + dz * dz);
            float h = r < 1 ? -.02f : .3f * smoothstep(1, 1.7f, r) + rolling(x, z, 30, .35f);
            return h + (hy - .3f) * smoothstep(30, -hz - 8, -z);
        };
        k.terrain(H);
        water.grid(-6, -11, 6, -4.4f, 60, 34, [](float, float) { return 0.f; }, [](float x, float z, float, V3) {
            float dx = (x + .1f) / 5.2f, dz = (z + 7.6f) / 2.6f;
            return dx * dx + dz * dz < 1 ? Paint{rgb(0xa8c0d0), M_ICE} : Paint{SNOW, M_SNOW};
        });
        // Rail fence curving round the back of the pond, as the photograph.
        for (int n = 0; n < 9; n++) {
            float a0 = PI * (.08f + .84f * n / 9), a1 = PI * (.08f + .84f * (n + 1) / 9);
            V3 a{-std::cos(a0) * 6.4f, 0, -7.6f - std::sin(a0) * 3.6f}, b{-std::cos(a1) * 6.4f, 0, -7.6f - std::sin(a1) * 3.6f};
            V3 m = (a + b) * .5f; m.y = H(m.x, m.z);
            k.add(fence(s, length(b - a) + .1f, 1.0f, 30u + uint32_t(n), rgb(0x7a6a5a)), M4::trs(m, Q::ry(std::atan2(-(b.z - a.z), b.x - a.x))));
        }
        cabin(k, home, .35f, 7, 6, 302);
        const V3 lt[] = {{-7, 0, 2}, {-11, 0, -2}, {-4.5f, 0, 5}};
        for (int n = 0; n < 3; n++) k.tree(home + lt[n], (5.5f + n) / spruceTop(s), 3020u + uint32_t(n), .4f, 1, {1, 1, 1}, 1.15f);
        k.lights.push_back({home + V3{1, 2.f, 9}, V3{1.6f, .95f, .45f} * 14, 20, .05f});
        k.forestSnow = 1.25f; k.forestTint = {.78f, .88f, 1.05f};
        k.tree(lens.at(20, 0, 15) * V3{1, 0, 1}, 13, 303, 1.15f, 0, k.forestTint, .9f);
        k.tree(lens.at(1230, 0, 17) * V3{1, 0, 1}, 15, 304, 1.15f, 0, k.forestTint, 1.f);
        k.forest(-80, 80, -140, -16, 200, 7, 17, 301, [&](V3 p) { return k.clearView(p, 60, 150, 1130) && dist2D(p, home) > 13; }, H);
        k.mountains(500, 1500, 280, 30);
        out->actionCenter = {-.1f, 0, -7.6f};
        break;
    }
    // ------------------------------------------------------------------ 20 Superior Shore (blue hour; frozen for ShoreSkate)
    // Open water (as the photograph): a snowy wooded point on the left whose trees are strung with coloured
    // lights mirrored in the calm lake; deep blue sky and water. ShoreSkate keeps the rocky shore and the ice.
    case 20: {
        bool frozen = story == int(Story::ShoreSkate);
        e.sunDir = normalize({-.5f, .3f, -.8f}); e.sunColor = V3{.6f, .7f, 1.f} * .5f;
        e.skyAmb = {.12f, .17f, .32f}; e.groundAmb = {.1f, .13f, .24f}; e.rim = {.4f, .5f, .9f};
        e.sky.zenith = {.03f, .08f, .24f}; e.sky.horizon = {.12f, .22f, .42f}; e.sky.groundHaze = {.1f, .19f, .38f};
        e.sky.sunDir = {0, -1, 0}; e.sky.sunColor = {0, 0, 0}; e.sky.stars = .15f; e.sky.clouds = .15f; e.sky.cloudShade = .7f;
        e.fog = {{.1f, .18f, .36f}, .0018f, 0, 60}; e.exposure = 1.45f; e.bloom = 1.6f; e.night = true;
        e.reflections = true;
        if (frozen) {
            e.waterLevel = 0;
            auto shore = [](float x) { return -9.f - 3.f * std::sin(x * .05f) - 1.5f * std::sin(x * .17f); };
            k.stat.grid(-80, -20, 80, 3, 120, 46, [&](float x, float z) {
                float edge = shore(x); float d = z - edge;
                return d > 0 ? .4f + .35f * fbm2(x * .2f, z * .2f, 4, 20) + d * .03f : -.3f;
            }, [&](float, float, float, V3 n) { return n.y < .7f ? Paint{rgb(0x5a5652), M_ROCK} : Paint{SNOW, M_SNOW}; });
            Rng r(20);
            for (int n = 0; n < 34; n++) {
                float x = r.range(-40, 40), z = shore(x) + r.range(-.5f, 6.f);
                k.add(rock(s, 2000u + uint32_t(n), V3{r.range(.5f, 1.6f), r.range(.35f, 1.f), r.range(.5f, 1.4f)}, .5f), M4::trs({x, .1f, z}, Q::ry(r.range(0, 6))));
            }
            water.grid(-120, -400, 120, -6, 60, 80, [](float, float) { return 0.f; }, [](float x, float z, float, V3) {
                float n = fbm2(x * .05f, z * .05f, 3, 4);
                return n > .25f ? Paint{SNOW * .97f, M_SNOW} : Paint{rgb(0x8eaec4), M_ICE};
            });
            e.climate = .6f;
            k.forestSnow = 1.2f;
            for (int n = 0; n < 14; n++) { float x = -60.f + n * 3.f; k.tree({x, .8f + .02f * -x, -14.f - 6 * hash01(uint32_t(n))}, 7 + 4 * hash01(uint32_t(n) + 40), 2010u + uint32_t(n), 1.f, 2); }
            k.forest(-120, -30, -60, -8, 30, 7, 16, 201, nullptr, [](float x, float) { return .8f + .02f * -x; });
            out->actionCenter = {4, 0, -24};
        } else {
            e.waterLevel = -.3f; e.climate = .5f;
            auto shoreX = [](float z) { float d = -z; return -1.4f + .31f * d + .0001f * d * d + 1.2f * std::sin(d * .35f); };
            auto H = [shoreX](float x, float z) {
                float e2 = shoreX(z) - x;  // > 0 on land
                return mix(-1.2f, .5f + .25f * fbm2(x * .2f, z * .2f, 3, 205) + .012f * std::max(0.f, e2), smoothstep(-.5f, 2.5f, e2));
            };
            k.stat.grid(-160, -260, 120, 3, 280, 200, H, [](float, float y, float, V3 n) {
                if (y < -.1f) return Paint{rgb(0x2a2c30), M_ROCK};
                return n.y < .6f ? Paint{rgb(0x4a4642), M_ROCK} : Paint{SNOW, M_SNOW};
            });
            water.grid(-1600, -3000, 1600, 3, 80, 120, [](float, float) { return -.3f; }, [](float, float, float, V3) { return Paint{rgb(0x0e2040), M_WATER}; });
            Rng r(20);
            // Shore boulders, snow capped.
            for (int n = 0; n < 40; n++) {
                float z = -r.range(5, 60), x = shoreX(z) + r.range(-1.5f, .8f);
                k.add(rock(s, 2000u + uint32_t(n), V3{r.range(.4f, 1.3f), r.range(.3f, .8f), r.range(.4f, 1.1f)}, .8f, M_ROCK, rgb(0x4a4640)), M4::trs({x, H(x, z) - .2f, z}, Q::ry(r.range(0, 6))));
            }
            // Snow-laden spruces on the point; those near the water wear coloured lights, mirrored in the lake.
            k.forestSnow = 1.25f; k.forestTint = {.7f, .8f, 1.f};
            for (int n = 0, tries = 0; n < 70 && tries < 600; tries++) {
                float z = -r.range(18, 60), x = shoreX(z) - r.range(1.5f, 9.f);
                if (!k.clearView({x, 0, z}, 45, 600, 1e9f)) continue;
                bool lit = shoreX(z) - x < 5.5f && -z < 55;
                k.tree({x, H(x, z), z}, r.range(3.5f, 7), 2020u + uint32_t(n), 1.1f, lit ? 2 : 0, k.forestTint, 1.1f);
                n++;
            }
            k.forest(-160, 60, -250, -30, 260, 9, 20, 201, [&](V3 p) { return shoreX(p.z) - p.x > 8 && k.clearView(p, 60, 250, 2000); }, H);
            // Coloured string lights over the shrubs along the water's edge.
            for (int n = 0; n < 8; n++) {
                float z0 = -9.f - n * 5.5f, z1 = z0 - 5;
                V3 a{shoreX(z0) - 1.2f, 0, z0}, b{shoreX(z1) - 1.4f, 0, z1}; a.y = H(a.x, a.z) + .7f; b.y = H(b.x, b.z) + .9f;
                k.add(stringLights(s, {a, b}, 26, 2050u + uint32_t(n), &k.lights, .25f), M4{});
            }
            out->actionCenter = {0, 0, -15};
        }
        k.mountains(1500, 2600, 220, 20);
        break;
    }
    // ------------------------------------------------------------------ 29 Meadow / 2 Blue-hour clearing (same clearing)
    // 29: frosted blue hour, the glowing cabin on a rise beyond the meadow (photo row ~210) with warm-lit trees.
    // 2: the same cabin seen at night from a hilltop; the clearing falls away to it, huge snow-laden spruces frame it.
    case 29: case 2: {
        bool night = plate == 2;
        bool court = story == int(Story::Snowballs);
        V3 home = night ? lens.at(680, 390, 60) : lens.at(680, lens.horizon, 70);
        if (night) {
            envBlueNight(e); e.sky.moon = 0; e.sky.stars = 1.1f; e.exposure = 1.55f;
            e.sky.zenith = {.006f, .014f, .05f}; e.sky.horizon = {.03f, .06f, .14f};
        } else envFrostDusk(e);
        const float hy = home.y, hz = home.z;
        auto H = [night, hy, hz](float x, float z) {
            float base = rolling(x, z, 29, .3f) + .6f * smoothstep(14, 22, -z) * (.5f + .5f * noise2(x * .1f, 1, 3));
            if (night) return base * (1 - smoothstep(8, 14, -z)) + hy * smoothstep(9, 40, -z) + std::max(0.f, -z - 85) * .35f;  // falls from 9 m so the cabin (row 390) shows over the brow
            return base + (hy - .3f) * smoothstep(38, -hz - 8, -z) + std::max(0.f, -z + hz - 25) * .3f;
        };
        k.terrain(H);
        cabin(k, home, .35f, 7, 6, 293, true, night);
        out->chimneys.push_back(home + V3{-1, 5.6f, -1});
        // Warm-lit trees beside the cabin and a soft glow on the snow.
        const V3 lt[] = {{-7, 0, 2}, {-11, 0, -2}, {-4.5f, 0, 5}, {6.5f, 0, -5}};
        for (int n = 0; n < 4; n++) k.tree(home + lt[n], (n == 3 ? 7.f : 5.5f + n) / spruceTop(s), 2900u + uint32_t(n), .4f, 1, {1, 1, 1}, 1.15f);
        k.lights.push_back({home + V3{-4, 2.5f, 6}, V3{1.6f, .95f, .45f} * 40, 22, .05f});
        k.forestSnow = 1.25f; k.forestTint = night ? V3{.55f, .65f, .9f} : V3{.78f, .88f, 1.05f};
        if (night) {
            k.photoTree(731, 556, 1.28f, 291);
            k.add(rock(s, 292, {.35f, .3f, .35f}, .8f, M_BARK, rgb(0x5a4030)), M4::translate(k.G(449, 589)));  // stump
            k.tree(lens.at(60, 0, 18) * V3{1, 0, 1}, 15, 294, 1.1f, 0, k.forestTint, .9f);
            k.tree(lens.at(1200, 0, 20) * V3{1, 0, 1}, 17, 295, 1.1f, 0, k.forestTint, 1.f);
            k.forest(-90, 90, -150, -14, 260, 9, 19, 296, [&](V3 p) {
                return dist2D(p, home) > 14 && k.clearView(p, 75, 200, 1100); }, H);
        } else {
            k.photoTree(court ? 1114.f : 974.f, 488, 1.38f, 295);
            k.photoTree(court ? 202.f : 584.f, 545, 1.56f, 296);
            k.tree(lens.at(20, 0, 16) * V3{1, 0, 1}, 14, 297, 1.15f, 0, k.forestTint, .9f);
            k.tree(lens.at(1220, 0, 18) * V3{1, 0, 1}, 16, 298, 1.15f, 0, k.forestTint, 1.f);
            k.forest(-90, 90, -150, -22, 220, 8, 19, 299, [&](V3 p) { return k.clearView(p, 60, 150, 1130) && dist2D(p, home) > 13; }, H);
            k.add(snowMound(s, 298, {3, .5f, 1.5f}), M4::translate(k.G(220, 392)));
            k.add(snowMound(s, 299, {2.5f, .45f, 1.3f}), M4::translate(k.G(680, 377)));
        }
        k.mountains(900, 2400, 380, 29);
        out->actionCenter = k.G(660, 490);
        break;
    }
    // ------------------------------------------------------------------ 4 Cathedral Valley (night clearing ringed by golden-lit spruces)
    case 4: {
        envWarmNight(e);
        // A flat snow clearing; a dark forested slope rises behind the lit trees, a canyon wall at the top right.
        auto H4 = [](float x, float z) {
            float d = -z;
            float slope = std::max(0.f, d - 17) * .62f * (.85f + .15f * noise2(x * .04f, 1, 4));
            float wall = 60 * smoothstep(8, 30, x) * smoothstep(38, 60, d) * (.8f + .2f * fbm2(x * .05f, z * .05f, 3, 41));
            return rolling(x, z, 4, .12f) + slope + wall;
        };
        k.terrain(H4, [](float x, float y, float z, V3 n) {
            if (-z > 19) return n.y < .55f ? Paint{rgb(0x3a3634), M_ROCK} : Paint{SNOW * .7f, M_SNOWSCRUB};  // forest floor under the canopy
            return snowPaint(x, y, z, n);
        });
        // The golden spruces of the photograph (base and top rows measured on the plate).
        k.litSpruce(180, 580, 60, 401, 1.15f);
        k.litSpruce(465, 450, 190, 402);
        k.litSpruce(640, 452, 300, 403, 1.1f);
        k.litSpruce(760, 450, 210, 404);
        k.litSpruce(970, 460, 170, 405);
        k.litSpruce(1185, 460, 160, 406);
        // The Yeti's young firs (unlit: he brings the stars).
        k.photoTree(1137, 568, 1.78f, 41);
        k.photoTree(518, 545, 1.50f, 42);
        // Dark forest up the slope and along the edges of the clearing.
        k.forestSnow = .35f; k.forestTint = {.5f, .55f, .5f};
        k.forest(-90, 90, -120, -18, 560, 9, 18, 44, nullptr, H4);
        k.forest(-60, -12, -20, -9, 14, 6, 11, 46, [&](V3 p) { return p.x < -8; }, H4);
        k.mountains(700, 2200, 520, 4);
        for (auto& l : k.lights) l.color = l.color * 2.6f;
        out->actionCenter = k.G(879, 542);
        break;
    }
    // ------------------------------------------------------------------ 11 Mountain Avenue / 25 Lantern Market (night avenue)
    // As the Banff photographs: facades outlined in warm bulbs, glowing shop fronts, lamps, lit spruces on the
    // sidewalks, the dark mountain closing the avenue. Plate 11's roadway is wet asphalt, plate 25's packed snow.
    case 11: case 25: {
        envWarmNight(e); e.sky.stars = .35f; e.exposure = 1.35f;
        e.sky.horizon = {.02f, .03f, .07f}; e.sky.zenith = {.003f, .006f, .02f};
        // Street converging to x~611 px at rows 405-410; cross street at row 591.
        V3 vanish = k.G(611, std::max(lens.horizon + 8.f, 405.f));
        float streetZ = vanish.z;
        const bool asphalt = plate == 11;
        k.terrain([](float x, float z) { float side = std::fabs(x) > 6.5f ? .15f : 0; return side + .03f * fbm2(x * .3f, z * .3f, 3, 11); },
                  [vanish, streetZ, asphalt](float x, float, float z, V3) {
                      float cx = vanish.x * (z / streetZ), dx = std::fabs(x - cx);
                      if (asphalt && dx < 5.2f) {
                          float slush = smoothstep(4.2f, 5.2f, dx) + .35f * smoothstep(.2f, .6f, noise2(x * .8f, z * .3f, 12));
                          return Paint{mix(rgb(0x2c2c32), rgb(0xb8bcc8), clamp(slush, 0, 1)), slush > .5f ? M_SNOW : M_STONE};
                      }
                      if (dx < 6.5f) return Paint{rgb(0xc8ccd6), M_SNOW};
                      return Paint{dx < 9.5f ? rgb(0x9a9aa2) : SNOW, dx < 9.5f ? M_STONE : M_SNOW};  // cleared sidewalk
                  });
        // Shops lining both sides of the avenue.
        Rng r(11);
        const uint32_t walls[] = {0xe8dcc4, 0xb85a3a, 0x6a8a9a, 0xd8c070, 0x8a5a7a, 0xc8b8a0, 0x7a4a3a};
        for (int side = -1; side <= 1; side += 2) {
            float z = -2;
            for (int n = 0; n < 12; n++) {
                BuildingOpts o; o.w = r.range(6, 9); o.d = 7; o.h = 3.2f; o.floors = 2 + (r.uni() < .4f); o.shopfront = true; o.wall = rgb(walls[r.below(7)]);
                o.wallMat = M_PAINT; o.brick = r.uni() < .3f; o.roof = rgb(0x3a3436); o.seed = 1100u + uint32_t(n * 2 + side); o.awning = (n & 1) ? rgb(0xb3262c) : rgb(0x2f6a3c);
                o.outline = true; o.garland = r.uni() < .45f; o.flatRoof = r.uni() < .4f;
                float x = side * (8.5f + o.d * .5f) + vanish.x * (z / streetZ);
                M4 t = M4::trs({x, 0, z - o.w * .5f}, Q::ry(-side * PI / 2));
                k.add(building(s, o, &k.lights, &t), t);
                z -= o.w + r.range(.2f, 1.2f);
                float cx = vanish.x * (z / streetZ);
                if (n % 2 == 0) { M4 lp = M4::translate({side * 7.2f + cx, 0, z}); k.add(lamppost(s, 3.6f, &k.lights, &lp), lp); }
                // Lit spruces on the sidewalk.
                k.tree({side * 7.9f + cx, 0, z + 2.5f}, r.range(2.2f, 3.2f) / spruceTop(s), 1150u + uint32_t(n * 2 + side), .25f, 1, {1, 1, 1}, 1.05f);
            }
        }
        // The mountain closing the vista: dark forest below, snow above.
        k.stat.append(mountainRange(s, 111, -1800, 1800, -900, -2200, 900, 520, 200, 40), M4::translate({vanish.x, 0, 0}));
        if (plate == 25) {
            // Packed-snow market: warm lights strung across the street.
            for (int n = 0; n < 5; n++) {
                float z = -10.f - n * 7, cx = vanish.x * (z / streetZ);
                k.add(stringLights(s, {{cx - 8, 4.4f, z}, {cx + 8, 4.4f, z - 1}}, 46, 250u + uint32_t(n), &k.lights, .7f, true), M4{});
            }
            out->chimneys.push_back(k.G(693, 478) + V3{-1.14f, 2.98f, -1.15f});
        } else {
            for (int n = 0; n < 3; n++) {
                float z = -14.f - n * 9, cx = vanish.x * (z / streetZ);
                k.add(stringLights(s, {{cx - 8, 4.8f, z}, {cx + 8, 4.8f, z - 1}}, 46, 110u + uint32_t(n), &k.lights, .6f, true), M4{});
            }
            e.reflections = true; e.waterLevel = .0f;  // wet asphalt mirrors the lights (see the water sheet below)
            water.grid(-13, -160, 9, 3, 44, 160, [](float, float) { return .005f; }, [vanish, streetZ](float x, float z, float, V3) {
                float dx = std::fabs(x - vanish.x * (z / streetZ));
                return dx < 4.3f ? Paint{rgb(0x1e1e24), M_ICE} : Paint{rgb(0xb8bcc8), M_SNOW};
            });
        }
        for (auto& l : k.lights) l.color = l.color * 1.4f;
        out->actionCenter = k.G(611, 520);
        break;
    }
    // ------------------------------------------------------------------ 31 Lantern Village (blue hour, brick cottages)
    case 31: {
        envBlueHour(e); e.sky.horizon = {.3f, .32f, .48f}; e.sky.zenith = {.05f, .08f, .2f}; e.sunColor = V3{.7f, .75f, 1.f} * .6f; e.skyAmb = {.2f, .24f, .4f}; e.exposure = 1.3f; e.bloom = 1.5f;
        k.terrain([](float x, float z) { return rolling(x, z, 31, .2f) + .9f * smoothstep(20, 45, -z) * smoothstep(-10, 40, x); });
        V3 homeA = k.G(251, 548), homeB = k.G(1030, 498), meet = k.G(620, 525);
        auto cottage = [&](V3 at, float yaw, uint32_t seed, float w) {
            BuildingOpts o; o.w = w; o.d = 6; o.h = 2.8f; o.brick = true; o.wall = rgb(0x9a4a36); o.roof = rgb(0x3a3436); o.seed = seed; o.door = rgb(0x2f5a3a);
            M4 t = M4::trs(at, Q::ry(yaw)); k.add(building(s, o, &k.lights, &t), t);
            out->chimneys.push_back(t.point({w * .28f * ((seed & 1) ? 1 : -1), 2.8f + 2.1f + .7f, -.72f}));
        };
        cottage(homeA + V3{-2.5f, 0, -6.5f}, .5f, 311, 7);
        cottage(homeB + V3{3, 0, -7}, -.45f, 312, 8);
        cottage(k.G(640, 440) + V3{0, 0, -6}, 0, 313, 6.5f);
        BuildingOpts w; w.w = 6; w.d = 5; w.h = 3; w.logs = true; w.seed = 314; w.wall = rgb(0x7a5a3a); w.outline = true;
        M4 wt = M4::trs(k.G(820, 450) + V3{0, 0, -4}, Q::ry(-.2f)); k.add(building(s, w, &k.lights, &wt), wt);
        k.add(fence(s, 9, .9f, 315), M4::trs(meet + V3{-6, 0, -3.5f}, Q::ry(.2f)));
        k.add(fence(s, 7, .9f, 316), M4::trs(meet + V3{7, 0, -4.5f}, Q::ry(-.15f)));
        k.tree(homeA + V3{-5, 0, -2}, 6.5f, 317, .4f, 1, {1, 1, 1}, 1.2f);
        k.tree(homeB + V3{6, 0, -1}, 6, 318, .4f, 1, {1, 1, 1}, 1.2f);
        k.forest(-70, 70, -110, -28, 90, 9, 18, 319);
        k.mountains(600, 2000, 520, 31);
        for (auto& l : k.lights) l.color = l.color * 1.4f;
        out->actionCenter = k.G(916, 562);
        break;
    }
    // ------------------------------------------------------------------ 22 Glacier Alpenglow (Lake McDonald, the elves' fir)
    case 22: {
        envBlueNight(e); e.aurora = true; e.climate = .32f;
        e.sunDir = normalize({-.83f, .8f, .4f}); e.sunColor = V3{.73f, .83f, 1.15f} * .43f * 2.2f; e.exposure = 1.5f;
        e.sky.horizon = {.03f, .05f, .12f}; e.sky.zenith = {.004f, .01f, .04f}; e.sky.stars = .8f;
        // Snow terrace, frozen lake beyond, alpenglow wall.
        k.stat.grid(-40, -26, 40, 3, 100, 58, [](float x, float z) { return .05f * fbm2(x * .2f, z * .2f, 3, 22) - .4f * smoothstep(-15, -19, z); },
                    [](float, float, float, V3) { return Paint{SNOW, M_SNOW}; });
        water.grid(-400, -900, 400, -16, 60, 60, [](float, float) { return -.4f; }, [](float x, float z, float, V3) {
            return fbm2(x * .04f, z * .04f, 3, 9) > .2f ? Paint{SNOW * .95f, M_SNOW} : Paint{rgb(0x7f9ab4), M_ICE}; });
        e.reflections = true; e.waterLevel = -.4f;
        k.stat.append(mountainRange(s, 221, -1600, 1600, -900, -1700, 780, 300, 220, 50), M4{});
        cabin(k, {-11, 0, -14}, .5f, 6, 5, 222);
        cabin(k, {14, 0, -15}, -.6f, 5, 4.5f, 223);
        // The elves' fir: height 2.64 m, radius 1.04 m.
        {
            SetInst i; i.mesh = lib.mesh("glacierFir", s, [](Style st) { return spruce(st, 2222, 2.64f / 1.08f * 1.0f, .5f, 0, 0); });
            i.m = M4::translate({2.11672f, 0, -8.23171f}); i.var = .3f; k.inst.push_back(i);
        }
        k.forest(-40, 40, -16, -11, 14, 5, 9, 224, [](V3 p) { return std::fabs(p.x - 2.1f) > 4; });
        out->actionCenter = {2.11672f, 0, -8.23171f};
        break;
    }
    // ------------------------------------------------------------------ 24 Evergreen Station
    case 24: {
        envFrostDusk(e); e.sky.horizon = {.85f, .62f, .55f};
        float trackZ = k.G(640, 456).z;
        k.terrain([&](float x, float z) { return rolling(x, z, 24, .25f) * smoothstep(1.5f, 4, std::fabs(z - trackZ)); });
        BuildingOpts d; d.w = 9; d.d = 5; d.h = 3.2f; d.logs = true; d.wall = rgb(0x6a4a2e); d.roof = rgb(0x2a4a3a); d.porch = true; d.seed = 241;
        M4 dt = M4::trs({-.9f, 0, -18.6f - 4.f}, Q::ry(-.52f)); k.add(building(s, d, &k.lights, &dt), dt);
        out->chimneys.push_back(dt.point({2.5f, 3.2f + 1.6f + .7f, -.6f}));
        k.forestSnow = 1.25f; k.forestTint = {.78f, .88f, 1.05f}; k.forest(-80, 80, -90, trackZ - 8, 130, 9, 20, 242, [](V3 p) { return dist2D(p, {-.9f, 0, -22.6f}) > 9; });
        k.forest(-70, 70, trackZ + 4, -8, 10, 5, 9, 243, [&](V3 p) { return std::fabs(p.x) > 14; });
        k.stat.append(mountainRange(s, 2401, -1400, 1400, -700, -1600, 520, 260, 160, 40), M4::translate({200, 0, 0}));
        out->actionCenter = {0, 0, trackZ};
        break;
    }
    // ------------------------------------------------------------------ 26 Cutter Lane (golden-lit spruces at dusk)
    case 26: {
        envWarmNight(e);  // dusk: a little more sky light than full night
        e.sky.zenith = {.012f, .022f, .06f}; e.sky.horizon = {.09f, .1f, .18f}; e.sky.groundHaze = {.08f, .09f, .15f};
        e.skyAmb = {.12f, .14f, .25f}; e.groundAmb = {.12f, .12f, .16f}; e.sunColor = V3{.6f, .68f, .95f} * .6f; e.exposure = 1.4f;
        // The sled lanes and the cutter run on flat snow; the dark forest rises behind the lit trees.
        auto H26 = [](float x, float z) {
            float d = -z;
            return rolling(x, z, 26, .12f) + std::max(0.f, d - 30) * .5f * (.85f + .15f * noise2(x * .04f, 2, 26));
        };
        k.terrain(H26, [](float x, float y, float z, V3 n) {
            if (-z > 32) return Paint{SNOW * .7f, M_SNOWSCRUB};
            return snowPaint(x, y, z, n);
        });
        k.litSpruce(100, 330, 120, 261, 1.6f);
        k.litSpruce(295, 330, 140, 262, 1.6f);
        k.litSpruce(520, 320, 160, 263, 1.5f);
        k.litSpruce(640, 322, 220, 264, 1.4f);
        k.litSpruce(770, 312, 180, 265, 1.5f);
        k.litSpruce(1080, 380, -10, 266, 1.3f);
        k.forestSnow = .4f; k.forestTint = {.55f, .6f, .55f};
        k.forest(-90, 90, -110, -31, 480, 9, 17, 267, nullptr, H26);
        k.forest(-70, -20, -31, -14, 16, 7, 12, 268, nullptr, H26);
        k.mountains(800, 2400, 620, 26);
        for (auto& l : k.lights) l.color = l.color * 2.4f;
        out->actionCenter = k.G(640, 494);
        break;
    }
    // ------------------------------------------------------------------ 28 Wreath Door / 10 Wreath Cabin
    // As the photographs: a red glazed door between two lit sidelights in a log wall that ends just left of
    // it, so the left of the picture is open snow, forest and mountains at dusk. Warm light spills on the
    // snowbanks. Plate 28 keeps the Wreath story's sill (934,538); plate 10 frames the door at the left.
    case 28: case 10: {
        envFrostDusk(e);
        e.sky.zenith = {.05f, .1f, .26f}; e.sky.horizon = {.42f, .46f, .62f}; e.sunColor = V3{1.2f, .8f, .6f} * .35f;
        e.skyAmb = {.2f, .26f, .46f}; e.groundAmb = {.16f, .2f, .34f}; e.exposure = 1.0f; e.bloom = 1.f;
        V3 sill = plate == 10 ? k.G(470, 560) : k.G(934, 538);
        const float wallLeft = plate == 10 ? 1.f : 1.27f;
        float wallZ = sill.z - .25f;
        auto H = [sill, wallZ](float x, float z) {
            float h = rolling(x, z, 28, .15f);
            // Shovelled snowbanks either side of the doorstep.
            float bank = std::exp(-std::pow((x - sill.x + 2.4f) / 1.6f, 2.f)) + std::exp(-std::pow((x - sill.x - 2.6f) / 1.8f, 2.f));
            return h + .55f * bank * smoothstep(wallZ + 3.5f, wallZ + .4f, z) * (.8f + .2f * fbm2(x * 2, z * 2, 2, 281));
        };
        k.terrain(H);
        MeshData wall;
        float L = 9 + wallLeft, x0 = sill.x - wallLeft;
        for (int row = 0; row < 14; row++) {
            float y = .14f + row * .27f; V3 c = rgb(0x6a4a32) * hashRange(uint32_t(row), .85f, 1.1f);
            wall.cylinder(M4::trs({x0 - .18f, y, wallZ}, Q::rz(-PI / 2)), .145f, .145f, L + .18f, P(c, M_WOOD), 12);
            // Corner: the side wall's logs run back from the left end.
            wall.cylinder(M4::trs({x0 + .02f, y + .135f, wallZ + .18f}, Q::rx(-PI / 2)), .145f, .145f, 6, P(c * .9f, M_WOOD), 10);
        }
        k.add(wall);
        // Red double-glazed door with sidelights, header and trim.
        MeshData door; V3 dc{sill.x, 0, wallZ + .1f};
        const V3 red = rgb(0x9a1a18), frame = rgb(0x7a1412);
        door.box(M4::translate(dc + V3{0, 1.05f, 0}), {.46f, 1.05f, .06f}, P(red, M_PAINT));
        for (int a = 0; a < 3; a++) for (int b = 0; b < 4; b++)
            door.box(M4::translate(dc + V3{-.27f + a * .27f, 1.0f + b * .29f, .05f}), {.11f, .12f, .015f}, P(rgb(0xffc77a), M_WINDOW));
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 sc = dc + V3{sd * .74f, 0, 0};
            door.box(M4::translate(sc + V3{0, 1.08f, 0}), {.2f, 1.08f, .05f}, P(frame, M_PAINT));
            for (int b = 0; b < 3; b++) door.box(M4::translate(sc + V3{0, .7f + b * .5f, .05f}), {.13f, .2f, .015f}, P(rgb(0xffc77a), M_WINDOW));
            door.box(M4::translate(sc + V3{sd * .23f, 1.12f, .03f}), {.05f, 1.14f, .08f}, P(frame, M_WOOD));
        }
        door.box(M4::translate(dc + V3{0, 2.22f, .03f}), {1.02f, .08f, .09f}, P(frame, M_WOOD));
        door.box(M4::translate(dc + V3{0, .03f, .14f}), {1.05f, .03f, .2f}, P(rgb(0x5a4a3a), M_WOOD));
        door.sphere(M4::trs(dc + V3{.36f, 1.0f, .08f}, {}, V3{1, 1, 1} * .035f), P(rgb(0xd9b13b), M_GOLD), 8, 6);
        k.add(door);
        // Light from the glazing spills onto the snow.
        k.lights.push_back({dc + V3{0, .9f, 1.6f}, V3{1.6f, .9f, .45f} * 2.2f, 9, .05f});
        k.lights.push_back({dc + V3{-1.6f, .6f, 1.2f}, V3{1.4f, .8f, .4f} * 1.2f, 7, .05f});
        V3 planter = k.G(plate == 10 ? 150.f : 120.f, plate == 10 ? 470.f : 560.f);
        MeshData pl; pl.roundBox(M4::translate(planter + V3{0, .2f, 0}), {.3f, .2f, .22f}, .04f, P(rgb(0xa8201c), M_PAINT), 2);
        pl.append(shrub(s, 281, .25f), M4::translate(planter + V3{0, .35f, 0}));
        k.add(pl);
        if (plate == 10) {  // the wreath already hangs on the cabin door
            MeshData wr = wreath(s, .26f); k.add(wr, M4::trs(dc + V3{0, 1.78f, .12f}, Q::rx(PI / 2)));
        }
        // The open landscape left of the cabin: snow field, birches and spruces, snowy mountains.
        k.forestTint = {.55f, .62f, .75f}; k.forestSnow = .8f;
        k.forest(-90, sill.x - 3, -110, -22, 160, 8, 18, 101, nullptr, H);
        Rng r(102);
        for (int n = 0; n < 18; n++) {
            V3 p{r.range(-60, sill.x - 4), 0, -r.range(18, 60)};
            k.add(bareTree(s, 1030u + uint32_t(n), r.range(6, 11), .2f), M4::translate(p));
        }
        k.stat.append(mountainRange(s, 2801, -2400, 1400, -900, -2200, 700, 250, 200, 40), M4{});
        out->actionCenter = sill;
        break;
    }
    // ------------------------------------------------------------------ 21 Driftless town (night main street, store sign)
    // The photograph looks up at a brick main street; with the original level lens the street sits 4.5 m below
    // the eye. The facade line, the sign and the lamp are measured on the plate. The Peek figure (cast at
    // px 902 / 10 m) looks over the parapet of the low third shop, whose roofline lands on row ~470.
    case 21: {
        envWarmNight(e); e.exposure = 1.4f; e.climate = 1.6f;
        e.sky.zenith = {.004f, .012f, .06f}; e.sky.horizon = {.02f, .05f, .16f}; e.sky.groundHaze = {.02f, .04f, .12f}; e.sky.stars = .15f;
        const float street = -4.5f;
        k.terrain([street](float x, float z) { return street + .03f * fbm2(x * .3f, z * .3f, 3, 21); },
                  [](float x, float, float z, V3) { return noise2(x * .4f, z * .4f, 22) > .45f ? Paint{SNOW * .75f, M_SNOW} : Paint{rgb(0x2a2a30), M_STONE}; });
        const V3 C{-.08f, 0, -8}, u{.6f, 0, -.8f}, nrm{.8f, 0, .6f};
        const float yaw = std::atan2(nrm.x, nrm.z);
        auto place = [&](BuildingOpts& o, V3 frontLeft) {
            V3 c = frontLeft + u * (o.w * .5f) - nrm * (o.d * .5f); c.y = street;
            M4 t = M4::trs(c, Q::ry(yaw)); k.add(building(s, o, &k.lights, &t), t);
        };
        BuildingOpts main; main.w = 12; main.d = 10; main.h = 4.4f; main.floors = 2; main.brick = true; main.wall = rgb(0x9a4a30);
        main.flatRoof = true; main.shopfront = true; main.garland = true; main.garlandY = 4.15f; main.wreath = false; main.seed = 2101; main.trim = rgb(0xd8d0c0);
        place(main, C - u * 12.f);
        BuildingOpts b2; b2.w = 4.5f; b2.d = 9; b2.h = 2.65f; b2.floors = 2; b2.brick = true; b2.wall = rgb(0xb8622e); b2.flatRoof = true; b2.outline = true; b2.shopfront = true; b2.seed = 2102;
        place(b2, C);
        BuildingOpts b3; b3.w = 6; b3.d = 8; b3.h = 3.5f; b3.floors = 1; b3.brick = true; b3.wall = rgb(0x8a4a30); b3.flatRoof = true; b3.outline = true; b3.shopfront = true; b3.seed = 2103;
        place(b3, {2.07f, 0, -9.2f});
        Rng r(21);
        float t = 10.7f;
        for (int n = 0; n < 6; n++) {
            BuildingOpts o; o.w = r.range(6, 9); o.d = 9; o.h = 3.f; o.floors = 1 + (n % 2); o.brick = true; o.wall = rgb(n % 2 ? 0x7a3a28 : 0x9a5a3a);
            o.flatRoof = true; o.outline = n < 3; o.shopfront = true; o.seed = 2110u + uint32_t(n);
            place(o, C + u * t); t += o.w + .2f;
        }
        // Store sign over the shop front (gold lettering) and the corner lamp.
        {
            V3 sp = C + u * -1.37f + nrm * .25f; sp.y = .18f;
            MeshData sg; sg.roundBox(M4{}, {1.35f, .3f, .05f}, .04f, P(rgb(0x1e2a22), M_PAINT), 2);
            for (int q = 0; q < 11; q++) sg.box(M4::translate({-1.1f + q * .22f, 0, .06f}), {.07f, .15f, .01f}, P(rgb(0xe0c070), M_GOLD));
            k.add(sg, M4::trs(sp, Q::ry(yaw)));
            k.lights.push_back({sp + nrm * 1.2f, V3{1.4f, 1.f, .55f}, 5, 0});
            M4 lp = M4::translate(C + u * -3.4f + nrm * .9f + V3{0, street, 0});
            k.add(lamppost(s, 5.1f, &k.lights, &lp), lp);
            M4 lp2 = M4::translate(C + u * 6.5f + nrm * .9f + V3{0, street, 0});
            k.add(lamppost(s, 4.6f, &k.lights, &lp2), lp2);
        }
        // Coloured strings across the far street, bare trees beyond the last shops.
        k.add(stringLights(s, {C + u * 24.f + nrm * .3f + V3{0, -1.2f, 0}, C + u * 34.f + nrm * 6.f + V3{0, -1.f, 0}}, 40, 2120, &k.lights, .4f), M4{});
        for (int n = 0; n < 5; n++) {
            V3 p = C + u * (14.f + n * 6) + nrm * (9.f + r.range(0, 4)); p.y = street;
            k.add(bareTree(s, 2130u + uint32_t(n), r.range(7, 11), .3f), M4::translate(p));
        }
        for (auto& l : k.lights) l.color = l.color * 1.3f;
        out->actionCenter = {2.5f, 0, -10};
        break;
    }
    // ------------------------------------------------------------------ 1 Yellowstone Falls (daylight)
    // Golden canyon walls dropping to a teal river, the falls at the head, forested snowy rims and a decorated
    // tree at the left edge. Depths scale with distance so the gorge stacks down the level frame.
    case 1: {
        envSun(e); e.sky.clouds = .3f; e.sky.zenith = {.08f, .22f, .58f}; e.sky.horizon = {.6f, .74f, .92f};
        e.fog = {{.7f, .78f, .9f}, .00045f, 0, 120}; e.climate = .3f;
        auto cx = [](float d) { return 30 * std::sin(d * .004f) - .03f * d; };
        auto floorAt = [](float d) { return d < 900 ? -std::min(6 + .32f * d, 150.f) : -60.f; };
        auto H = [cx, floorAt](float x, float z) {
            float d = std::max(-z, 0.f);
            float W = 30 + .42f * d, e2 = std::fabs(x - cx(d)) - W;
            float fl = floorAt(d), rim = 4 + .07f * d + 20 * fbm2(x * .01f, z * .01f, 3, 11);
            float t = smoothstep(-W * .55f, W * .05f, e2);
            float y = mix(fl, rim, t);
            if (t > .02f && t < .98f) y = fl + terrace(y - fl, 6 + d * .03f);
            // Near rim ledge on the left (snow, where the tree stands).
            if (d < 14 && x < -1.5f + d * .25f) y = std::max(y, .1f * fbm2(x * .3f, z * .3f, 2, 13));
            return y;
        };
        auto paint = [cx, floorAt](float x, float y, float z, V3 n) {
            float d = std::max(-z, 0.f);
            if (y < floorAt(d) + 1.5f && d > 20) return Paint{rgb(0x2a7a78), M_WATER};
            if (n.y > .72f) return Paint{SNOW, M_SNOW};
            float band = .5f + .5f * noise2(y * .03f, x * .002f, 14);
            return Paint{mix(mix(rgb(0xa86a40), rgb(0xd8b878), band), rgb(0xe0dcd0), smoothstep(.4f, .8f, noise2(x * .02f, y * .05f, 15))), M_SANDSTONE};
        };
        k.stat.grid(-60, -80, 60, 4, 160, 120, H, paint);
        k.stat.grid(-900, -1500, 900, -79, 300, 200, H, paint);
        k.stat.grid(-5000, -6000, 5000, -1499, 200, 120, H, paint);
        // The falls: a water sheet from the upper floor down to the gorge, with mist.
        MeshData falls = waterfallSheet(24, 90);
        for (auto& v : falls.v) { v.n[0] = 0; v.n[1] = 0; v.n[2] = 1; }
        k.add(falls, M4::translate({cx(905), -150, -905}));
        out->mist.push_back({cx(895), -150, -895});
        // Dark forest along both rims.
        Rng r(1);
        const GpuMesh* sp[3]; for (int v = 0; v < 3; v++) sp[v] = k.spruceMesh(v, 0, .6f);
        for (int n = 0, tries = 0; n < 900 && tries < 8000; tries++) {
            float d = r.range(30, 2600), x = r.range(-1, 1) * (60 + d * .8f);
            float W = 30 + .42f * d; if (std::fabs(x - cx(d)) < W * 1.05f) continue;
            float sc = r.range(1.4f, 2.4f) * (1 + d * .001f);
            SetInst i; i.mesh = sp[r.below(3)]; i.m = M4::trs({x, H(x, -d) - .3f, -d}, Q::ry(r.range(0, TAU)), {sc, sc, sc}); i.var = r.uni(); k.inst.push_back(i);
            n++;
        }
        // The decorated tree at the left edge of the picture.
        { V3 p = k.G(-30, 560); M4 t = M4::translate(p); k.add(grandTree(s, 101, 3.4f, &k.lights, &t), t); }
        out->actionCenter = k.G(120, 577);
        break;
    }
    // ------------------------------------------------------------------ 5-9, 15 Canyon river at night (Zion)
    // Red sandstone walls under a black sky, a sandy bank with a grand decorated tree heaped with presents,
    // the permanent campfire ring on the sand and a milky long-exposure river. Plate 5 is the overlook
    // with the tree the sleigh clears.
    case 5: case 6: case 7: case 8: case 9: case 15: {
        envCanyonNight(e);
        e.climate = 0;
        const bool overlook = plate == 5;
        struct Cfg { float tx, ty, th; int gifts; std::vector<V2> river, valley; float half; };
        Cfg c;
        switch (plate) {
        case 5:  c = {405, 553.8f, 3.2f, 0, {}, {{0, 40}, {0, -200}, {60, -600}, {0, -1500}, {0, -3200}}, 0}; break;
        case 7:  c = {390, 640, 3.4f, 0, {{40, -2}, {10, -5.2f}, {3, -6.3f}, {0, -6.8f}, {-3, -7.5f}, {-6, -10}, {-12, -16}, {-30, -30}}, {{0, 40}, {6, -60}, {40, -400}, {70, -1000}, {0, -3200}}, 1.6f}; break;
        case 8:  c = {30, 450, 4.3f, 18, {{34, -1}, {16, -7.5f}, {7, -12.5f}, {-1, -19}, {-10, -32}, {-22, -60}, {-30, -110}}, {{0, 40}, {-6, -60}, {-30, -300}, {0, -1000}, {0, -3200}}, 5.f}; break;
        case 15: c = {390, 470, 3.7f, 30, {{30, -1}, {14, -5.5f}, {4.7f, -7.4f}, {3.2f, -8.9f}, {.6f, -9.8f}, {-1.5f, -10.8f}, {-4, -12}, {-9, -14}, {-20, -18}, {-40, -30}}, {{0, 40}, {6, -60}, {40, -400}, {70, -1000}, {0, -3200}}, 2.f}; break;
        default: c = {390, 420, 6.0f, 34, {{30, -2}, {13, -8.5f}, {7, -11.5f}, {3, -14.5f}, {-1, -17.5f}, {-5, -25}, {-6, -45}, {4, -90}}, {{0, 40}, {6, -60}, {40, -400}, {70, -1000}, {0, -3200}}, 4.2f}; break;
        }
        float camSide = 0; if (!overlook) polyDist(c.river, 0, 0, &camSide);
        // One height field for every grid so the seams agree.
        auto H = [c, overlook, camSide](float x, float z) {
            float d = std::max(-z, 0.f);
            // The overlook's promontory falls away right behind the tree, so no canyon floor is ever in view.
            float floorY = overlook ? -.6f - 600 * smoothstep(6.5f, 45, d) * (1 - smoothstep(1600, 3100, d)) : 0.f;
            float h = floorY + .05f * fbm2(x * .5f, z * .5f, 3, 61);
            if (!overlook) {
                float side; float dr = polyDist(c.river, x, z, &side);
                h -= .75f * (1 - smoothstep(c.half - 1.4f, c.half + .5f, dr));
                bool farBank = side * camSide < 0;
                if (farBank) h += smoothstep(c.half, c.half + 7, dr) * (.55f + .45f * fbm2(x * .15f, z * .15f, 3, 62));
            }
            float W = overlook ? 150 + .35f * d : 34 + .3f * d;
            float e = polyDist(c.valley, x, z) - W;
            float n4 = .5f + .5f * fbm2(x * .0035f, z * .0035f, 4, 64);
            float hills = (overlook ? 120.f : 34.f) * smoothstep(-W * .35f, W * .35f, e) * (.55f + .45f * fbm2(x * .012f, z * .012f, 4, 63));
            // Overlook: walls from 40 m below to 160 m above the camera, the left side the higher (as the photograph).
            float raw = overlook ? 0.f : smoothstep(0, 70, e) * (190 + 230 * n4);
            float close = 0;
            if (overlook) {
                // Three rock masses over a floor lost in the dark (photograph: the left wall tops out at y 80 px,
                // the right at y 310, the central peak at y 400 - below eye level).
                struct Mass { float cx, cz, rx, rz, top; };
                const Mass ms[] = {{-290, -300, 240, 250, 70}, {40, -760, 150, 120, -135}, {270, -430, 120, 170, -40}};
                float best = h;
                for (int i = 0; i < 3; i++) {
                    const Mass& q = ms[i];
                    float dx = (x - q.cx) / q.rx, dz = (z - q.cz) / q.rz;
                    float rr = std::sqrt(dx * dx + dz * dz) + .22f * fbm2(x * .01f, z * .01f, 4, 80u + uint32_t(i));
                    float prof = smoothstep(1.f, .62f, rr) * (.85f + .15f * fbm2(x * .03f, z * .03f, 3, 90u + uint32_t(i)));
                    best = std::max(best, mix(floorY, q.top + 18 * fbm2(x * .02f, z * .02f, 3, 95), prof));
                }
                return best;
            } else {
                float ridge = 1 - std::fabs(noise2(x * .0045f, 7, 72));
                close = smoothstep(1300, 1420, d) * (120 + 380 * ridge * ridge + 40 * fbm2(x * .03f, z * .03f, 3, 73));
            }
            float cliff = raw > 1 ? terrace(raw + 25 * fbm2(x * .02f, z * .02f, 3, 65), 46) : raw;
            return h + hills + std::max(cliff, close);
        };
        auto paint = [c, overlook](float x, float y, float z, V3 n) {
            float d = std::max(-z, 0.f);
            float floorY = overlook ? -.6f - 600 * smoothstep(6.5f, 45, d) * (1 - smoothstep(1600, 3100, d)) : 0.f;
            float rel = y - floorY;
            if (!overlook && d < 120 && rel < 2.5f) {
                float dr = polyDist(c.river, x, z);
                if (dr < c.half + .2f && y < -.25f) return Paint{rgb(0x3a3a36), M_ROCK};                   // river bed
                float g = noise2(x * 1.7f, z * 1.7f, 66);
                if (rel > .45f && g > .35f && n.y > .8f) return Paint{SNOW * .92f, M_SNOW};                // snow patches on the far bank
                return Paint{mix(rgb(0x7a5a46), rgb(0x9a7458), .5f + .5f * g), M_STONE};                  // red-tan sand
            }
            if (n.y < .6f) {  // sandstone face: red strata, the high walls capped with pale Navajo sandstone
                V3 red = mix(rgb(0x6a281d), rgb(0x9a4a34), .5f + .5f * noise2(x * .01f, z * .01f, 69));
                float cap = overlook ? smoothstep(-10, 60, y + 25 * noise2(x * .02f, z * .02f, 70))
                                     : smoothstep(250, 360, rel + 50 * noise2(x * .006f, z * .006f, 70));
                return Paint{mix(red, rgb(0xb8a496), cap), M_SANDSTONE};
            }
            return Paint{SNOW * .85f, M_SNOWSCRUB};  // ledges and talus: snow dusting broken by dark scrub
        };
        k.stat.grid(-46, -72, 46, 4, 184, 152, H, paint);
        k.stat.grid(-430, -470, 430, -71, 200, 140, H, paint);
        k.stat.grid(-2800, -3200, 2800, -469, 420, 200, H, paint);
        if (overlook) {
            e.sky.horizon = e.sky.groundHaze = e.sky.zenith;  // pure black down to the dark canyon floor
            e.fog = {e.sky.zenith, .0009f, 0, 150};  // the canyon floor melts into the black sky
            e.sunDir = normalize({.35f, .6f, .72f});
        }
        if (!overlook) {
            water.grid(-46, -72, 46, 4, 92, 76, [](float, float) { return -.32f; }, [c](float x, float z, float, V3) {
                return polyDist(c.river, x, z) < c.half + .9f ? Paint{rgb(0x6a8a92), M_WATER} : Paint{rgb(0x3a3a36), M_ROCK}; });
            e.reflections = true; e.waterLevel = -.32f; e.waterGlow = .5f;
        }
        // The grand tree (and presents) on the sand.
        V3 tb = k.G(c.tx, c.ty); if (overlook) tb.y = -.6f;
        {
            M4 t = M4::translate(tb);
            k.add(grandTree(s, 5000u + uint32_t(plate), c.th, &k.lights, &t), t);
            if (c.gifts) k.add(presentPile(s, 5100u + uint32_t(plate), c.th * .36f * .9f, c.gifts), t);
        }
        Rng r(500u + uint32_t(plate));
        // Dry willow and rabbitbrush along the banks; dark juniper on the talus.
        const GpuMesh* brushM[3]; const GpuMesh* juniperM[2];
        for (int v = 0; v < 3; v++) brushM[v] = lib.mesh("brush" + std::to_string(v), s, [v](Style st) { return brushTuft(st, 600u + uint32_t(v), 1.f, v == 2 ? rgb(0x8a5a3c) : rgb(0xa47a50)); });
        for (int v = 0; v < 2; v++) juniperM[v] = lib.mesh("juniper" + std::to_string(v), s, [v](Style st) { return shrub(st, 610u + uint32_t(v), 1.f, .25f); });
        auto addI = [&](const GpuMesh* m, V3 p, float sc, float yaw, V3 tint = {1, 1, 1}) {
            SetInst i; i.mesh = m; i.m = M4::trs(p, Q::ry(yaw), {sc, sc, sc}); i.tint = tint; i.var = r.uni(); k.inst.push_back(i);
        };
        if (!overlook) {
            for (int n = 0, tries = 0; n < 260 && tries < 4000; tries++) {
                V3 p{r.range(-45, 45), 0, -r.range(4, 70)};
                float side; float dr = polyDist(c.river, p.x, p.z, &side);
                bool farBank = side * camSide < 0;
                if (dr < c.half + .8f) continue;
                if (!farBank && (dist2D(p, tb) < c.th * .7f + 1.5f || -p.z < 11)) continue;   // keep the beach open
                if (!farBank && r.uni() < .75f) continue;
                if (farBank && dr > c.half + 22) continue;
                p.y = H(p.x, p.z) - .05f;
                addI(brushM[r.below(3)], p, r.range(.7f, 1.7f) * (1 + -p.z * .01f), r.range(0, TAU));
                n++;
            }
            // Boulders in the river and on the banks (snow capped on the far side).
            for (int n = 0; n < 26; n++) {
                float u = r.uni(); size_t seg = size_t(r.below(int(c.river.size()) - 1));
                V2 a = c.river[seg], b = c.river[seg + 1];
                V3 p{mix(a.x, b.x, u), 0, mix(a.y, b.y, u)};
                if (-p.z < 6 || -p.z > 45) continue;
                V3 dir = normalize(V3{b.y - a.y, 0, -(b.x - a.x)});
                p = p + dir * r.range(-c.half, c.half * 1.6f);
                float side; float dr = polyDist(c.river, p.x, p.z, &side);
                bool farBank = side * camSide < 0 && dr > c.half;
                p.y = std::max(H(p.x, p.z), -.4f);
                float sz = r.range(.25f, .7f);
                k.add(rock(s, 5200u + uint32_t(n), {sz * 1.3f, sz * .7f, sz}, farBank ? .85f : 0, M_ROCK, rgb(0x4a4440)), M4::trs(p, Q::ry(r.range(0, 6))));
            }
            // Sandstone boulders at the near water's edge.
            for (int n = 0; n < 3; n++) {
                V3 p = k.G(1060.f + n * 90, 470.f + n * 22); if (polyDist(c.river, p.x, p.z) < c.half + .5f) continue;
                k.add(rock(s, 5300u + uint32_t(n), {r.range(.4f, .7f), r.range(.25f, .4f), .45f}, 0, M_ROCK, rgb(0x4e4842)), M4::trs(p, Q::ry(r.range(0, 6))));
            }
        }
        // Juniper and pinyon dotting the talus below the walls.
        for (int n = 0, tries = 0; n < 700 && tries < 9000; tries++) {
            float d = overlook ? r.range(60, 900) : r.range(25, 900);
            V3 p{r.range(-1, 1) * (20 + d * .75f), 0, -d};
            float W = overlook ? 150 + .35f * d : 34 + .3f * d, ev = polyDist(c.valley, p.x, p.z) - W;
            if (ev < -W * .3f || ev > 30) continue;
            p.y = H(p.x, p.z) - .2f;
            addI(juniperM[r.below(2)], p, r.range(.4f, .95f) * (1 + d * .002f), r.range(0, TAU), V3{.45f, .55f, .45f});
            n++;
        }
        // Permanent campfires on the sand (the original's canyon rigs; its hearth print is 244 px wide at scale 1).
        struct Rig { int plate; float x, y, sc; };
        const Rig rigs[] = {{6, 740, 500, 1}, {8, 346.9f, 577.4f, 1.77f}, {9, 740, 559.7f, 1}, {15, 677.8f, 537.8f, .8f}};
        for (auto& rg : rigs) if (rg.plate == plate) {
            V3 p = lens.ground(rg.x, rg.y); float depth = -p.z;
            p.y = .05f; out->fires.push_back({p, clamp(244.f * rg.sc * depth / lens.focal * .75f, .4f, 2.f)});
        }
        out->actionCenter = overlook ? tb : k.G(640, 470);
        break;
    }
    // ------------------------------------------------------------------ 3 Lantern Court (cabin village in a forest basin, dusk)
    // The photograph is aerial; the level lens instead looks from a forested ridge down into the basin: log
    // lodges round a circle with a lit tree, the red lodge at the back, warm windows, frosted forest all round.
    case 3: {
        envFrostDusk(e); e.sky.horizon = {.62f, .6f, .7f}; e.exposure = 1.25f; e.climate = .5f; e.fog.density = .0011f;
        const float floorY = -24; const V3 C{0, floorY, -120};
        auto H = [floorY](float x, float z) {
            float d = -z;
            float h = mix(0.f, floorY, smoothstep(6, 45, d)) + 1.5f * fbm2(x * .03f, z * .03f, 3, 31) * smoothstep(60, 90, d);
            return h + std::max(0.f, d - 250) * .45f * (.7f + .3f * fbm2(x * .01f, z * .01f, 3, 32));
        };
        k.terrain(H, nullptr, 120, 300, 1200, 3000);
        // Lodges round the circle (the red lodge at the back faces the camera).
        struct Lodge { float a, w, d; bool red; };
        const Lodge L[] = {{PI * .5f, 14, 8, true}, {PI * .12f, 11, 7, false}, {PI * .88f, 12, 7, false}, {-PI * .22f, 12, 8, false}, {PI * 1.22f, 12, 8, false}, {PI * .32f, 9, 6, false}, {PI * .7f, 9, 6, false}};
        for (int n = 0; n < 7; n++) {
            V3 p = C + V3{std::cos(L[n].a) * 34, 0, -std::sin(L[n].a) * 30};
            BuildingOpts o; o.w = L[n].w; o.d = L[n].d; o.h = 3; o.floors = L[n].red ? 2 : 1; o.logs = !L[n].red; o.porch = true; o.outline = n < 3;
            o.wall = L[n].red ? rgb(0xa01c1c) : rgb(0xa8743e); o.wallMat = M_PAINT; o.roof = rgb(0x3a2e28); o.seed = 310u + uint32_t(n);
            float yaw = std::atan2(C.x - p.x, C.z - p.z);
            M4 t = M4::trs(p, Q::ry(yaw)); k.add(building(s, o, &k.lights, &t), t);
        }
        { M4 t = M4::trs(C, Q{}, {1.4f, 1.4f, 1.4f}); k.add(grandTreeColour(s, 330, 6, &k.lights, &t), t); }
        k.lights.push_back({C + V3{0, 4, 6}, V3{1.6f, .8f, .45f} * 60, 30, .05f});
        k.forestSnow = 1.25f; k.forestTint = {.72f, .82f, 1.f};
        k.forest(-200, 200, -420, -8, 700, 10, 24, 33, [&](V3 p) { return dist2D(p, C) > 52 && k.clearView(p, 95, 40, 1260); }, H);
        k.mountains(1200, 3000, 600, 3);
        out->actionCenter = C;
        break;
    }
    // ------------------------------------------------------------------ 14 Lighthouse on the cliff (Split Rock at night)
    // The beacon (308,106) is the lamp room. The level lens puts the lake 31 m below the eye: the promontory
    // rises from it on the left, its top falling toward the camera; the lake runs into a deep blue sky.
    case 14: {
        envBlueNight(e); e.sky.moon = 0; e.sky.stars = .2f; e.climate = .4f; e.exposure = 1.55f;
        e.sky.zenith = {.012f, .022f, .08f}; e.sky.horizon = {.035f, .055f, .16f}; e.sky.groundHaze = {.035f, .055f, .16f};
        e.fog = {{.035f, .055f, .16f}, .0022f, 0, 80};
        const float sea = -31.f, ls = 1.3f;
        V3 beacon = lens.at(308, 106, 120);
        V3 base{beacon.x, beacon.y - 10.2f * ls, beacon.z};
        auto H = [base, sea](float x, float z) {
            float edge = -27 + 4 * fbm2(x * .05f, z * .05f, 3, 141);
            float front = -92 + 6 * fbm2(x * .04f, 3, 2, 144); float inside = smoothstep(edge + 2, edge - 5, x) * smoothstep(-178, -160, z) * smoothstep(front + 1.5f, front - 2.5f, z);
            float top = base.y - .3f + .8f * fbm2(x * .08f, z * .08f, 3, 142);
            return mix(sea - 3, top, inside);
        };
        k.stat.grid(-170, -200, 10, -70, 300, 220, H, [](float x, float y, float z, V3 n) {
            if (n.y > .72f) return Paint{SNOW * .9f, M_SNOW};
            return Paint{mix(rgb(0x5a4434), rgb(0x8a6a4a), .5f + .5f * noise2(x * .1f, y * .2f + z * .1f, 143)), M_ROCK};
        });
        water.grid(-3000, -3000, 3000, -18, 60, 60, [sea](float, float) { return sea; }, [](float, float, float, V3) { return Paint{rgb(0x0c1a3a), M_WATER}; });
        e.reflections = true; e.waterLevel = sea;
        M4 lt = M4::trs(base, Q::ry(.3f), {ls, ls, ls});
        k.add(lighthouse(s, &k.lights, &lt), lt);
        // Keeper's house with Christmas lights, birches behind.
        {
            V3 p = base + V3{-13, 0, 5}; p.y = H(p.x, p.z) - .3f;
            BuildingOpts o; o.w = 10; o.d = 7; o.h = 3; o.floors = 2; o.brick = true; o.wall = rgb(0xb8743e); o.roof = rgb(0x6a2a20); o.outline = true; o.seed = 1401;
            M4 t = M4::trs(p, Q::ry(.3f)); k.add(building(s, o, &k.lights, &t), t);
            for (int n = 0; n < 4; n++) { V3 q = base + V3{-24.f + n * 4, 0, -6.f + n}; q.y = H(q.x, q.z); k.add(bareTree(s, 1402u + uint32_t(n), 9, .4f), M4::translate(q)); }
        }
        // The Christmas lights wash the cliff face warm.
        k.lights.push_back({base + V3{-6, -10, 48}, V3{1.5f, .95f, .5f} * 260, 60, 0});
        k.lights.push_back({base + V3{12, -20, 50}, V3{1.2f, .8f, .45f} * 200, 60, 0});
        out->actionCenter = base;
        break;
    }
    // ------------------------------------------------------------------ 17 Forest cabin (night, roof outlined with lights)
    // Looking down a snowy slope at a log cabin's gable (peak at 820,370) between huge snow-laden spruces.
    case 17: {
        envBlueNight(e); e.sky.moon = 0; e.sky.stars = .9f; e.climate = 1.5f; e.exposure = 1.5f;
        BuildingOpts o; o.w = 8; o.d = 7; o.h = 2.6f; o.roofPitch = .9f; o.logs = true; o.wall = rgb(0x5a3e2a); o.roof = rgb(0x3a2e28); o.seed = 1701; o.wreath = false;
        V3 peak = lens.at(820, 370, 20);
        const float g = peak.y - (o.h + o.d * .5f * o.roofPitch);
        auto H = [g](float x, float z) { return mix(0.f, g, smoothstep(-2, -9, z)) + .25f * fbm2(x * .1f, z * .1f, 3, 171); };
        k.terrain(H);
        M4 t = M4::trs({peak.x, g, peak.z}, Q::ry(PI / 2));
        k.add(building(s, o, &k.lights, &t), t);
        {   // Bulbs along the gable facing the camera, a lit gable window.
            float rh = o.d * .5f * o.roofPitch, xe = -o.w / 2 - .5f;
            V3 a = t.point({xe, o.h - .25f, o.d / 2 + .55f}), b = t.point({xe, o.h + rh + .1f, 0}), c = t.point({xe, o.h - .25f, -o.d / 2 - .55f});
            k.add(stringLights(s, {a, b, c}, 70, 1702, &k.lights, 0, true), M4{});
            MeshData w; w.box(M4::translate({-o.w / 2 - .08f, o.h * .6f, 0}), {.05f, .5f, .6f}, P(rgb(0xffc77a), M_WINDOW));
            w.box(M4::translate({-o.w / 2 - .08f, o.h + rh * .35f, 0}), {.05f, .35f, .4f}, P(rgb(0xffc77a), M_WINDOW));
            k.add(w, t);
            k.lights.push_back({t.point({-o.w / 2 - 2, o.h * .7f, 0}), V3{1.5f, .9f, .45f}, 8, .05f});
        }
        {   // Small lit tree with a star by the cabin.
            V3 p = lens.at(320, 0, 16); p.y = g; M4 tt = M4::trs(p, Q{}, {.8f, 1, .8f});
            k.add(grandTree(s, 1703, 4.4f, &k.lights, &tt), tt);
        }
        k.forestSnow = 1.15f;
        k.tree(lens.at(40, 0, 14) * V3{1, 0, 1} + V3{0, g, 0}, 15, 1704, .95f);
        k.tree(lens.at(1250, 0, 15) * V3{1, 0, 1} + V3{0, g, 0}, 17, 1705, .95f);
        k.forest(-90, 90, -120, -16, 260, 10, 22, 1706, [peak](V3 p) { float px = 640 + p.x * 1020 / -p.z; return dist2D(p, peak) > 10 && (px < 330 || px > 1200 || p.z < -34); }, H);
        out->actionCenter = {peak.x, g, peak.z};
        break;
    }
    // ------------------------------------------------------------------ 19 Salt flats under the Milky Way
    case 19: {
        envBlueNight(e); e.sky.moon = 0; e.sky.stars = 1.3f; e.sky.milkyWay = 1; e.climate = 0; e.exposure = 1.5f;
        e.sky.zenith = {.004f, .008f, .03f}; e.sky.horizon = {.05f, .06f, .12f}; e.sky.groundHaze = {.06f, .07f, .12f};
        e.sunColor = V3{.5f, .55f, .75f} * .35f; e.skyAmb = {.07f, .08f, .14f}; e.groundAmb = {.07f, .07f, .1f};
        e.fog = {{.05f, .06f, .11f}, .00012f, 0, 300};
        k.terrain([](float x, float z) { return .02f * fbm2(x * .3f, z * .3f, 2, 19); }, [](float, float, float, V3) { return Paint{rgb(0xa8acb8), M_SALT}; });
        k.stat.append(mountainRange(s, 191, -9000, 9000, -4200, -8000, 210, 150, 260, 40), M4{});
        // Golden lights of a town along the foot of the range.
        {
            MeshData town; Rng r(192);
            for (int n = 0; n < 160; n++) {
                float x = r.range(-3500, 2000), z = -r.range(4150, 4300);
                town.sphere(M4::trs({x, r.range(1, 30), z}, {}, V3{1, 1, 1} * r.range(2.5f, 5.5f)), P(V3{1.7f, 1.0f, .4f} * .5f, M_LAMP), 5, 3);
            }
            k.add(town);
        }
        V3 tb = k.G(200, 598); M4 t = M4::translate(tb);
        k.add(grandTree(s, 1901, 2.85f, &k.lights, &t), t);
        k.add(presentPile(s, 1902, 2.85f * .33f, 12), t);
        out->actionCenter = tb;
        break;
    }
    // ------------------------------------------------------------------ 12 Town tree (blue night, multicolour tree, brick block, bare tree)
    // The camera stands on a rise; the tree (base 10 m below the eye) reaches row ~100.
    case 12: {
        envBlueNight(e); e.sky.moon = 0; e.sky.stars = .3f; e.climate = .5f; e.exposure = 1.45f;
        e.sky.zenith = {.008f, .025f, .14f}; e.sky.horizon = {.025f, .07f, .3f}; e.sky.groundHaze = {.03f, .07f, .25f};
        e.fog = {{.025f, .07f, .3f}, .03f, 0, 38};
        const float g = -10;
        auto H = [g](float x, float z) { return mix(0.f, g, smoothstep(-3, -9, z)) + .05f * fbm2(x * .2f, z * .2f, 2, 12); };
        k.terrain(H);
        {
            V3 p{(380 - 640) * 25 / lens.focal, g, -25}; M4 t = M4::trs(p, Q{}, {.65f, 1, .65f});
            k.add(grandTreeColour(s, 1201, 13.5f, &k.lights, &t), t);
        }
        {
            BuildingOpts o; o.w = 24; o.d = 10; o.h = 3.f; o.floors = 3; o.brick = true; o.wall = rgb(0x9a5a3e); o.flatRoof = true; o.shopfront = false; o.wreath = false; o.seed = 1202;
            M4 t = M4::trs({14, g, -21}, Q::ry(-.3f)); k.add(building(s, o, &k.lights, &t), t);
            M4 lp = M4::translate({-1.5f, g, -17}); k.add(lamppost(s, 3.4f, &k.lights, &lp), lp);
        }
        k.add(bareTree(s, 1203, 13, .2f), M4::translate({(840 - 640) * 32 / lens.focal, g, -32}));
        
        
        out->actionCenter = {0, g, -25};
        break;
    }
    // ------------------------------------------------------------------ 16 Grand Canyon rim at sunset
    case 16: {
        e.sunDir = normalize({-.85f, .16f, .25f}); e.sunColor = V3{1.6f, .95f, .65f} * 1.5f;
        e.skyAmb = {.3f, .3f, .46f}; e.groundAmb = {.3f, .25f, .3f}; e.rim = {.9f, .6f, .5f};
        e.sky.zenith = {.13f, .2f, .42f}; e.sky.horizon = {.95f, .6f, .48f}; e.sky.groundHaze = {.6f, .45f, .5f};
        e.sky.sunDir = normalize({-.9f, -.02f, -.35f}); e.sky.sunColor = {1.5f, .7f, .4f}; e.sky.sunGlow = .5f; e.sky.sunSize = 0; e.sky.clouds = .25f; e.sky.cloudShade = .3f;
        e.fog = {{.55f, .44f, .55f}, .00013f, 0, 300}; e.climate = .35f; e.exposure = 1.05f;
        auto H = [](float x, float z) {
            float d = -z;
            float edge = 11.5f + 1.5f * std::sin(x * .09f) + noise1(x * .2f, 161);
            if (d < edge) return .08f * fbm2(x * .3f, z * .3f, 3, 162);
            float m = smoothstep(.0f, .45f, fbm2(x * .0016f, z * .0016f, 4, 163));
            float h = -terrace(d * mix(.3f, .02f, m), 18 + d * .025f);
            
            h = mix(h, 20.f + 30 * fbm2(x * .002f, 9, 3, 164), smoothstep(3300, 3700, d));   // far rim
            return mix(.08f * fbm2(x * .3f, z * .3f, 3, 162), h, smoothstep(edge, edge + 6, d));
        };
        auto paint = [](float x, float y, float z, V3 n) {
            if (-z < 40 && y > -2) return Paint{SNOW, M_SNOW};
            if (n.y < .62f) return Paint{mix(rgb(0x9a4a34), rgb(0xd09060), .5f + .5f * noise2(y * .02f, x * .001f, 165)), M_SANDSTONE};
            if (y > -1) return Paint{SNOW, M_SNOW};
            return Paint{mix(rgb(0xa86a50), rgb(0xd8b8a8), .5f + .5f * noise2(x * .01f, z * .01f, 166)), M_ROCK};
        };
        k.stat.grid(-70, -60, 70, 4, 140, 64, H, paint);
        k.stat.grid(-1600, -1600, 1600, -59, 320, 160, H, paint);
        k.stat.grid(-7000, -6500, 7000, -1599, 280, 120, H, paint);
        // Rail fence along the rim, tree with presents.
        const V2 fl[] = {{100, 600}, {400, 515}, {760, 470}, {1280, 440}};
        for (int n = 0; n < 3; n++) {
            V3 a = k.G(fl[n].x, fl[n].y), b = k.G(fl[n + 1].x, fl[n + 1].y); V3 m = (a + b) * .5f; float L = length(b - a);
            k.add(fence(s, L, .95f, 1610u + uint32_t(n), rgb(0x6a5038)), M4::trs(m, Q::ry(std::atan2(-(b.z - a.z), b.x - a.x))));
        }
        V3 tb = k.G(820, 560); M4 t = M4::translate(tb);
        k.add(grandTree(s, 1620, 2.85f, &k.lights, &t), t);
        k.add(presentPile(s, 1621, 2.85f * .33f, 12), t);
        out->actionCenter = tb;
        break;
    }
    // ------------------------------------------------------------------ 18 Joshua Tree desert at dusk
    case 18: {
        e.sunDir = normalize({-.25f, .3f, -.9f}); e.sunColor = V3{1.f, .65f, .5f} * .7f;
        e.skyAmb = {.2f, .2f, .32f}; e.groundAmb = {.18f, .13f, .12f}; e.rim = {1.f, .6f, .45f};
        e.sky.zenith = {.03f, .06f, .18f}; e.sky.horizon = {.78f, .46f, .32f}; e.sky.groundHaze = {.42f, .3f, .3f};
        e.sky.sunDir = normalize({-.25f, -.05f, -1}); e.sky.sunColor = {1.2f, .6f, .3f}; e.sky.sunGlow = .5f; e.sky.sunSize = 0; e.sky.clouds = 0;
        e.sky.moon = 1; e.sky.moonDir = normalize(lens.at(720, 180, 1) - V3{0, lens.eye, 0}); e.sky.stars = .15f;
        e.fog = {{.38f, .28f, .3f}, .0025f, 0, 40}; e.climate = 0; e.exposure = 1.35f;
        k.terrain([](float x, float z) { return .1f * fbm2(x * .2f, z * .2f, 3, 18) + 3 * smoothstep(150, 400, -z) * (.5f + .5f * fbm2(x * .01f, z * .01f, 3, 181)); },
                  [](float x, float, float z, V3) { return Paint{mix(rgb(0x7a6050), rgb(0x9a8068), .5f + .5f * noise2(x * .7f, z * .7f, 182)), M_STONE}; });
        Rng r(18);
        // Granite boulder piles in the middle distance, single boulders in the foreground.
        for (int pile = 0; pile < 14; pile++) {
            V3 c{r.range(-260, 260), 0, -r.range(45, 260)};
            for (int n = 0; n < 7; n++) {
                float sz = r.range(2.5f, 8.f) * (1 + -c.z * .004f);
                V3 p = c + V3{r.range(-12, 12), r.range(0, sz * .6f), r.range(-8, 8)};
                k.add(rock(s, 1800u + uint32_t(pile * 10 + n), {sz, sz * r.range(.6f, .9f), sz * .8f}, 0, M_ROCK, rgb(0x9a8070)), M4::trs(p, Q::ry(r.range(0, 6))));
            }
        }
        k.add(rock(s, 1890, {1.4f, 1.f, 1.2f}, 0, M_ROCK, rgb(0x8a7262)), M4::translate(k.G(60, 590)));
        k.add(rock(s, 1891, {1.1f, .8f, 1.f}, 0, M_ROCK, rgb(0x8a7262)), M4::translate(k.G(1180, 595)));
        const GpuMesh* jt[3]; for (int v = 0; v < 3; v++) jt[v] = lib.mesh("joshua" + std::to_string(v), s, [v](Style st) { return joshuaTree(st, 1810u + uint32_t(v), 1.f); });
        const GpuMesh* tuft = lib.mesh("yucca", s, [](Style st) { return brushTuft(st, 1820, 1.f, rgb(0x6a7a44)); });
        auto put = [&](const GpuMesh* m, V3 p, float sc) { SetInst i; i.mesh = m; i.m = M4::trs(p, Q::ry(r.range(0, TAU)), {sc, sc, sc}); i.var = r.uni(); k.inst.push_back(i); };
        put(jt[0], k.G(200, 520), 4.2f);
        put(jt[1], k.G(1060, 505), 4.6f);
        for (int n = 0; n < 40; n++) { V3 p{r.range(-120, 120), 0, -r.range(14, 140)}; if (std::fabs(p.x) < 4 && p.z > -20) continue; put(jt[r.below(3)], p, r.range(3, 6)); }
        for (int n = 0; n < 160; n++) { V3 p{r.range(-60, 60), 0, -r.range(4, 80)}; if (dist2D(p, k.G(480, 560)) < 2.5f) continue; put(tuft, p, r.range(.4f, .9f)); }
        V3 tb = k.G(480, 560); M4 t = M4::translate(tb);
        k.add(grandTree(s, 1830, 2.9f, &k.lights, &t), t);
        k.add(presentPile(s, 1831, 2.9f * .33f, 16), t);
        out->actionCenter = tb;
        break;
    }
    default: {
        envCool(e);
        k.terrain([](float x, float z) { return rolling(x, z, 12, .35f); });
        k.forest(-90, 90, -140, -26, 110, 8, 18, 160u + uint32_t(plate), nullptr);
        k.mountains(700, 2600, 420.f, 12u + uint32_t(plate));
        break;
    }
    }

    if (mini) {  // the miniature set is a hand-made model: slightly brighter, cosier light
        e.exposure *= 1.05f; e.fog.density *= .8f;
    }
    // Upload.
    auto upload = [&](MeshData& m) -> const GpuMesh* {
        if (m.v.empty()) return nullptr;
        auto* g = new GpuMesh(); g->upload(gpu, m); return g;  // owned for the lifetime of the program
    };
    out->stat = upload(k.stat);
    out->water = upload(water);
    out->inst = std::move(k.inst);
    out->lights = std::move(k.lights);
    return out;
}

} // namespace wp
