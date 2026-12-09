// The 30 photographic plates of the original, rebuilt as 3D sets. Landmarks are
// anchored with the original lens (lens.ground(px,py)), so choreography that was
// staged against a photograph lands on the right spot of the new set.
#include "world.hpp"
#include "../core/random.hpp"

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

    const GpuMesh* spruceMesh(int v, bool lit = false, float snow = .75f) {
        std::string key = "spruce" + std::to_string(v) + (lit ? "L" : "") + std::to_string(int(snow * 10));
        return lib.mesh(key, s, [v, lit, snow](Style st) { return spruce(st, 1000u + uint32_t(v), 10.f, snow, 0, lit); });
    }
    void tree(V3 p, float h, uint32_t seed, float snow = .75f, bool lit = false, V3 tint = {1, 1, 1}) {
        SetInst i; i.mesh = spruceMesh(int(seed % 6), lit, snow); float k = h / 10.f;
        i.m = M4::trs(p, Q::ry(hash01(seed) * TAU), {k, k * hashRange(seed + 1, .92f, 1.08f), k}); i.tint = tint; i.var = hash01(seed + 7);
        inst.push_back(i);
        if (lit) for (int n = 0; n < 4; n++) {
            float a = n * 1.57f + hash01(seed) * 3; float y = h * (.25f + n * .17f);
            lights.push_back({p + V3{std::cos(a) * h * .25f, y, std::sin(a) * h * .25f}, V3{1.3f, .7f, .3f} * .4f, h * 1.4f, .3f});
        }
    }
    // Photo tree: a young fir whose leader tip is at .99 * height (the Yeti seats stars there).
    void photoTree(float px, float py, float h, uint32_t seed, bool lit = false) {
        tree(G(px, py), .99f * h / spruceTop(s), seed, .8f, lit);
    }
    void forest(float x0, float x1, float z0, float z1, int n, float h0, float h1, uint32_t seed, std::function<bool(V3)> keep = nullptr, std::function<float(float, float)> ground = nullptr) {
        Rng r(seed);
        for (int k = 0; k < n * 3 && n > 0; k++) {
            V3 p{r.range(x0, x1), 0, r.range(z0, z1)};
            if (keep && !keep(p)) continue;
            if (ground) p.y = ground(p.x, p.z);
            float d = -p.z; float h = r.range(h0, h1) * (1 + d * .002f);
            tree(p, h, seed * 131u + uint32_t(k), r.range(.55f, .9f));
            if (--n <= 0) break;
        }
    }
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
void envWarmNight(SetEnv& e) {  // warm-lit dusk/night streets and doorways
    e.sunDir = {-.58f, .78f, .26f}; e.sunColor = V3{1.28f, .83f, .55f} * 1.25f * 1.3f;
    e.skyAmb = V3{.16f, .19f, .32f}; e.groundAmb = V3{.26f, .2f, .18f}; e.rim = {.9f, .6f, .35f};
    e.sky.zenith = {.012f, .02f, .06f}; e.sky.horizon = {.12f, .12f, .22f}; e.sky.groundHaze = {.16f, .14f, .2f};
    e.sky.sunDir = {0, -1, 0}; e.sky.sunColor = {0, 0, 0}; e.sky.stars = .7f; e.sky.moon = 1; e.sky.moonDir = normalize({.45f, .42f, -1});
    e.sky.clouds = .15f; e.sky.cloudShade = .9f;
    e.fog = {{.12f, .11f, .15f}, .006f, .03f, 20}; e.night = true; e.exposure = 1.15f;
}
void envBlueNight(SetEnv& e) {  // moonlit / aurora nights
    e.sunDir = {-.5f, .62f, .6f}; e.sunColor = V3{.55f, .68f, 1.0f} * .9f;
    e.skyAmb = {.12f, .16f, .3f}; e.groundAmb = {.14f, .17f, .26f}; e.rim = {.4f, .55f, .9f};
    e.sky.zenith = {.006f, .012f, .04f}; e.sky.horizon = {.05f, .08f, .16f}; e.sky.groundHaze = {.07f, .09f, .15f};
    e.sky.sunDir = {0, -1, 0}; e.sky.sunColor = {0, 0, 0}; e.sky.stars = 1; e.sky.moon = 1; e.sky.moonDir = normalize({-.5f, .5f, -1});
    e.sky.clouds = .1f; e.sky.cloudShade = .9f; e.sky.auroraColor = {.1f, 1.f, .45f};
    e.fog = {{.06f, .08f, .14f}, .004f, .02f, 25}; e.night = true; e.exposure = 1.35f;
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

// A log cabin (front faces +z), optionally with porch light.
void cabin(Kit& k, V3 at, float yaw, float w, float d, uint32_t seed, bool lit = true) {
    BuildingOpts o; o.w = w; o.d = d; o.h = 2.6f; o.logs = true; o.wall = rgb(0x6a4a32); o.roof = rgb(0x3a2e28); o.seed = seed; o.lit = lit; o.door = rgb(0x4a2e1e);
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
    // ------------------------------------------------------------------ 13 Ribbon Rink (night forest pond)
    case 13: {
        envBlueNight(e); e.sky.aurora = 0; e.exposure = 1.5f;
        e.skyAmb = {.2f, .22f, .38f}; e.groundAmb = {.22f, .22f, .3f}; e.sunColor = V3{.6f, .68f, .95f} * 1.1f;
        e.reflections = true; e.waterLevel = 0;
        k.terrain([](float x, float z) {
            float dx = x / 6.2f, dz = (z + 9.4f) / 3.6f; float r = std::sqrt(dx * dx + dz * dz);
            return r < 1 ? -.02f : .25f * smoothstep(1, 1.6f, r) + rolling(x, z, 13, .3f) * smoothstep(1.2f, 2.5f, r);
        });
        water.grid(-6.6f, -13.6f, 6.6f, -5.2f, 64, 40, [](float, float) { return 0.f; }, [](float x, float z, float, V3) {
            float dx = x / 6.2f, dz = (z + 9.4f) / 3.6f; bool in = dx * dx + dz * dz < 1;
            return in ? Paint{rgb(0x9fb6c8), M_ICE} : Paint{SNOW, M_SNOW};
        });
        // Boards around the rink and two warm lamps.
        for (int n = 0; n < 72; n++) {
            float a = TAU * n / 72; V3 p{std::cos(a) * 6.5f, 0, -9.4f + std::sin(a) * 3.85f};
            if (p.z > -7.2f) continue;
            k.add(fence(s, .6f, .5f, 13 + n, rgb(0x5a4030)), M4::trs(p, Q::ry(-a + PI / 2)));
        }
        M4 la = M4::translate({-3.9f, 0, -14.3f}), lb = M4::translate({2.04f, 0, -14.5f});
        k.add(lamppost(s, 2.9f, &k.lights, &la, {1.f, .62f, .32f}), la);
        k.add(lamppost(s, 2.35f, &k.lights, &lb, {1.f, .7f, .45f}), lb);
        k.lights.push_back({{-3.8f, 3.4f, -3}, {.5f, .45f, .45f}, 9, 0});
        for (auto& l : k.lights) l.color = l.color * 1.6f;
        k.forest(-40, 40, -60, -16, 70, 6, 13, 131, [](V3 p) { return std::fabs(p.x) > 3 || p.z < -22; });
        k.mountains(400, 1400, 320, 13);
        out->actionCenter = {0, 0, -9.4f};
        break;
    }
    // ------------------------------------------------------------------ 30 Lantern Pond
    case 30: {
        envBlueHour(e); e.reflections = true; e.waterLevel = 0;
        k.terrain([](float x, float z) {
            float dx = (x + .1f) / 5.2f, dz = (z + 7.6f) / 2.6f; float r = std::sqrt(dx * dx + dz * dz);
            return r < 1 ? -.02f : .3f * smoothstep(1, 1.7f, r) + rolling(x, z, 30, .35f);
        });
        water.grid(-6, -11, 6, -4.4f, 60, 34, [](float, float) { return 0.f; }, [](float x, float z, float, V3) {
            float dx = (x + .1f) / 5.2f, dz = (z + 7.6f) / 2.6f;
            return dx * dx + dz * dz < 1 ? Paint{rgb(0xa8c0d0), M_ICE} : Paint{SNOW, M_SNOW};
        });
        k.add(fence(s, 12, .9f, 30, rgb(0x6a5038)), M4::translate({0, 0, -11.2f}));
        std::vector<V3> path{{-6, 2.1f, -11.4f}, {-2, 2.0f, -11.6f}, {2, 2.0f, -11.6f}, {6, 2.1f, -11.4f}};
        for (int n = 0; n < 5; n++) { M4 t = M4::translate({-5.f + n * 2.5f, 0, -11.6f}); k.add(lamppost(s, 1.9f, &k.lights, &t, {1.f, .7f, .4f}), t); }
        k.add(stringLights(s, path, 40, 30, &k.lights, .25f), M4{});
        k.forest(-45, 45, -70, -14, 80, 6, 14, 301);
        cabin(k, {-14, 0, -26}, .35f, 6, 5, 302);
        k.mountains(500, 1500, 280, 30);
        out->actionCenter = {-.1f, 0, -7.6f};
        break;
    }
    // ------------------------------------------------------------------ 20 Superior Shore (open water / frozen)
    case 20: {
        envCool(e); e.sky.clouds = .6f; e.sky.horizon = {.72f, .74f, .8f};
        bool frozen = story == int(Story::ShoreSkate);
        e.reflections = true; e.waterLevel = 0;
        // Rocky shore in the foreground, lake from the horizon to the shore line.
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
        if (frozen) {
            water.grid(-120, -400, 120, -6, 60, 80, [](float, float) { return 0.f; }, [](float x, float z, float, V3) {
                float n = fbm2(x * .05f, z * .05f, 3, 4);
                return n > .25f ? Paint{SNOW * .97f, M_SNOW} : Paint{rgb(0x8eaec4), M_ICE};
            });
            e.climate = .6f;
        } else {
            water.grid(-600, -2600, 600, -6, 80, 120, [](float, float) { return 0.f; }, [](float, float, float, V3) { return Paint{rgb(0x1a3040), M_WATER}; });
            e.climate = .8f;
        }
        k.forest(-120, -30, -60, -8, 30, 7, 16, 201, nullptr, [](float x, float) { return .8f + .02f * -x; });
        k.mountains(1500, 2600, 220, 20);
        out->actionCenter = frozen ? V3{4, 0, -24} : V3{0, 0, -15};
        break;
    }
    // ------------------------------------------------------------------ 29 Meadow / 2 Blue-hour clearing (same clearing)
    case 29: case 2: {
        bool night = plate == 2;
        if (night) { envBlueNight(e); e.aurora = true; } else envCool(e);
        k.terrain([](float x, float z) { return rolling(x, z, 29, .3f) + .6f * smoothstep(14, 22, -z) * (.5f + .5f * noise2(x * .1f, 1, 3)); });
        bool court = story == int(Story::Snowballs);
        if (night) {
            k.photoTree(731, 556, 1.28f, 291);
            k.add(rock(s, 292, {.35f, .3f, .35f}, .8f, M_BARK, rgb(0x5a4030)), M4::translate(k.G(449, 589)));  // stump
            cabin(k, k.G(300, 300) + V3{0, 0, 0}, .4f, 7, 6, 293);
            k.forest(-60, 60, -90, -18, 110, 8, 18, 294, [&](V3 p) { return dist2D(p, k.G(300, 300)) > 8; });
        } else {
            k.photoTree(court ? 1114.f : 974.f, 488, 1.38f, 295);
            k.photoTree(court ? 202.f : 584.f, 545, 1.56f, 296);
            k.forest(-70, 70, -95, -22, 120, 8, 19, 297, [](V3 p) { return std::fabs(p.x) > 10 || p.z < -34; });
            k.add(snowMound(s, 298, {3, .5f, 1.5f}), M4::translate(k.G(220, 392)));
            k.add(snowMound(s, 299, {2.5f, .45f, 1.3f}), M4::translate(k.G(680, 377)));
        }
        k.mountains(900, 2400, 380, 29);
        out->actionCenter = k.G(660, 490);
        break;
    }
    // ------------------------------------------------------------------ 4 Cathedral Valley (warm night, lamp-lit spruces)
    case 4: {
        envWarmNight(e); e.exposure = 1.25f;
        e.sky.horizon = {.16f, .13f, .2f};
        k.terrain([](float x, float z) {
            float canyon = -18 * smoothstep(-26, -34, z) * smoothstep(-6, 18, x);  // valley drops away beyond
            return rolling(x, z, 4, .28f) + canyon;
        }, snowPaint);
        k.photoTree(1137, 568, 1.78f, 41, true);
        k.photoTree(518, 545, 1.50f, 42, true);
        k.tree(k.G(-40, 420) + V3{-1, 0, 0}, 13, 43);  // big spruce at the west edge
        k.forest(-80, -12, -70, -14, 40, 8, 18, 44);
        k.forest(12, 90, -120, -45, 30, 8, 16, 45);
        k.mountains(700, 2200, 420, 4);
        // Warm glow from the lit trees.
        for (auto& l : k.lights) l.color = l.color * 2.2f;
        out->actionCenter = k.G(879, 542);
        break;
    }
    // ------------------------------------------------------------------ 11 Mountain Avenue / 25 Lantern Market (warm dusk street)
    case 11: case 25: {
        envWarmNight(e); e.sky.horizon = {.28f, .22f, .32f}; e.sky.zenith = {.03f, .045f, .12f}; e.exposure = 1.1f;
        e.sky.stars = .4f;
        // Street converging to x~611 px at rows 405-410; cross street at row 591.
        V3 vanish = k.G(611, std::max(lens.horizon + 8.f, 405.f));
        float streetZ = vanish.z;
        k.terrain([](float x, float z) { float side = std::fabs(x) > 6.5f ? .15f : 0; return side + .05f * fbm2(x * .3f, z * .3f, 3, 11); },
                  [](float x, float, float z, V3) { return std::fabs(x) < 6.5f ? Paint{rgb(0xd8dce6), M_SNOW} : Paint{SNOW, M_SNOW}; });
        // Shops lining both sides of the avenue.
        Rng r(11);
        const uint32_t walls[] = {0xe8dcc4, 0xb85a3a, 0x6a8a9a, 0xd8c070, 0x8a5a7a, 0xc8b8a0, 0x7a4a3a};
        for (int side = -1; side <= 1; side += 2) {
            float z = -2;
            for (int n = 0; n < 12; n++) {
                BuildingOpts o; o.w = r.range(6, 9); o.d = 7; o.h = 3.2f; o.floors = 2 + (r.uni() < .3f); o.shopfront = true; o.wall = rgb(walls[r.below(7)]);
                o.wallMat = M_PAINT; o.brick = r.uni() < .3f; o.roof = rgb(0x3a3436); o.seed = 1100u + uint32_t(n * 2 + side); o.awning = (n & 1) ? rgb(0xb3262c) : rgb(0x2f6a3c);
                float x = side * (8.5f + o.d * .5f) + vanish.x * (z / streetZ);
                M4 t = M4::trs({x, 0, z - o.w * .5f}, Q::ry(-side * PI / 2));
                k.add(building(s, o, &k.lights, &t), t);
                z -= o.w + r.range(.2f, 1.2f);
                if (n % 2 == 0) { M4 lp = M4::translate({side * 7.2f + vanish.x * (z / streetZ), 0, z}); k.add(lamppost(s, 3.6f, &k.lights, &lp), lp); }
            }
        }
        // Mountain closing the vista.
        k.stat.append(mountainRange(s, 111, -1800, 1800, -900, -2200, 900, 500, 200, 40), M4::translate({vanish.x, 0, 0}));
        if (plate == 25) {
            // Packed-snow market: lanterns strung across, stalls.
            for (int n = 0; n < 4; n++) {
                float z = -10.f - n * 7;
                k.add(stringLights(s, {{-8, 4.2f, z}, {8, 4.2f, z - 1}}, 30, 250u + uint32_t(n), &k.lights, .6f), M4{});
            }
            out->chimneys.push_back(k.G(693, 478) + V3{-1.14f, 2.98f, -1.15f});
        } else {
            for (int n = 0; n < 3; n++) k.add(stringLights(s, {{-8, 4.6f, -14.f - n * 9}, {8, 4.6f, -15.f - n * 9}}, 30, 110u + uint32_t(n), &k.lights, .5f), M4{});
        }
        for (auto& l : k.lights) l.color = l.color * 1.3f;
        out->actionCenter = k.G(611, 520);
        break;
    }
    // ------------------------------------------------------------------ 31 Lantern Village (blue hour, brick cottages)
    case 31: {
        envBlueHour(e); e.sky.horizon = {.5f, .42f, .58f};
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
        BuildingOpts w; w.w = 6; w.d = 5; w.h = 3; w.logs = true; w.seed = 314; w.wall = rgb(0x7a5a3a);
        M4 wt = M4::trs(k.G(820, 450) + V3{0, 0, -4}, Q::ry(-.2f)); k.add(building(s, w, &k.lights, &wt), wt);
        k.add(fence(s, 9, .9f, 315), M4::trs(meet + V3{-6, 0, -3.5f}, Q::ry(.2f)));
        k.add(fence(s, 7, .9f, 316), M4::trs(meet + V3{7, 0, -4.5f}, Q::ry(-.15f)));
        k.tree(homeA + V3{-5, 0, -2}, 4.5f, 317, .7f, true);
        k.tree(homeB + V3{6, 0, -1}, 5, 318, .7f, true);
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
        e.sky.horizon = {.12f, .1f, .2f}; e.sky.stars = .8f;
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
            SetInst i; i.mesh = lib.mesh("glacierFir", s, [](Style st) { return spruce(st, 2222, 2.64f / 1.08f * 1.0f, .5f, 0, false); });
            i.m = M4::translate({2.11672f, 0, -8.23171f}); i.var = .3f; k.inst.push_back(i);
        }
        k.forest(-40, 40, -16, -11, 14, 5, 9, 224, [](V3 p) { return std::fabs(p.x - 2.1f) > 4; });
        out->actionCenter = {2.11672f, 0, -8.23171f};
        break;
    }
    // ------------------------------------------------------------------ 24 Evergreen Station
    case 24: {
        envSun(e);
        float trackZ = k.G(640, 456).z;
        k.terrain([&](float x, float z) { return rolling(x, z, 24, .25f) * smoothstep(1.5f, 4, std::fabs(z - trackZ)); });
        BuildingOpts d; d.w = 9; d.d = 5; d.h = 3.2f; d.logs = true; d.wall = rgb(0x6a4a2e); d.roof = rgb(0x2a4a3a); d.porch = true; d.seed = 241;
        M4 dt = M4::trs({-.9f, 0, -18.6f - 4.f}, Q::ry(-.52f)); k.add(building(s, d, &k.lights, &dt), dt);
        out->chimneys.push_back(dt.point({2.5f, 3.2f + 1.6f + .7f, -.6f}));
        k.forest(-80, 80, -90, trackZ - 8, 130, 9, 20, 242, [](V3 p) { return dist2D(p, {-.9f, 0, -22.6f}) > 9; });
        k.forest(-70, 70, trackZ + 4, -8, 10, 5, 9, 243, [&](V3 p) { return std::fabs(p.x) > 14; });
        k.mountains(900, 2400, 480, 24);
        out->actionCenter = {0, 0, trackZ};
        break;
    }
    // ------------------------------------------------------------------ 26 Cutter Lane (Christmas trees, canyon, snow terrace)
    case 26: {
        envSun(e);
        k.terrain([](float x, float z) {
            float hill = std::max(0.f, (-z - 9) * .25f) * smoothstep(5, -25, x);  // sled run rises up-left
            float canyon = -22 * smoothstep(-40, -50, z) * smoothstep(-10, 20, x);
            return rolling(x, z, 26, .25f) + hill + canyon;
        }, snowPaint);
        for (int n = 0; n < 7; n++) k.tree(k.G(700.f + n * 70, 430.f - (n % 3) * 8) + V3{0, 0, -2}, 4.f + (n % 3), 260u + uint32_t(n), .6f, n % 2 == 0);
        k.forest(-80, -10, -80, -12, 50, 8, 18, 261);
        k.forest(10, 90, -40, -15, 24, 7, 15, 262);
        k.mountains(800, 2400, 520, 26);
        for (auto& l : k.lights) l.color = l.color * .8f;
        out->actionCenter = k.G(640, 494);
        break;
    }
    // ------------------------------------------------------------------ 28 Wreath Door / 10 Wreath Cabin
    case 28: case 10: {
        if (plate == 28) envWarmNight(e); else envCool(e);
        if (plate == 28) { e.exposure = 1.2f; }
        V3 sill = k.G(934, 538);
        k.terrain([](float x, float z) { return rolling(x, z, 28, .15f); });
        // Cabin wall facing the camera with a glazed door at the sill.
        float wallZ = sill.z - .25f;
        MeshData wall;
        for (int row = 0; row < 14; row++) {
            float y = .14f + row * .27f; V3 c = rgb(0x6a4a32) * hashRange(uint32_t(row), .85f, 1.1f);
            wall.cylinder(M4::trs({sill.x - 8, y, wallZ}, Q::rz(-PI / 2)), .145f, .145f, 16, P(c, M_WOOD), 12);
        }
        k.add(wall);
        // Door with glass panes, muntins and header.
        MeshData door; V3 dc{sill.x, 0, wallZ + .1f};
        door.box(M4::translate(dc + V3{0, 1.05f, 0}), {.5f, 1.05f, .06f}, P(rgb(0x5a2e1e), M_PAINT));
        for (int a = 0; a < 2; a++) for (int b = 0; b < 3; b++) door.box(M4::translate(dc + V3{-.18f + a * .36f, 1.35f + b * .26f, .05f}), {.15f, .1f, .015f}, P(rgb(0xffc77a), M_WINDOW));
        door.box(M4::translate(dc + V3{0, 2.18f, .03f}), {.62f, .08f, .08f}, P(rgb(0x4a2a1a), M_WOOD));
        door.box(M4::translate(dc + V3{-.56f, 1.1f, .03f}), {.06f, 1.12f, .08f}, P(rgb(0x4a2a1a), M_WOOD));
        door.box(M4::translate(dc + V3{.56f, 1.1f, .03f}), {.06f, 1.12f, .08f}, P(rgb(0x4a2a1a), M_WOOD));
        door.sphere(M4::trs(dc + V3{.38f, 1.0f, .08f}, {}, V3{1, 1, 1} * .035f), P(rgb(0xd9b13b), M_GOLD), 8, 6);
        k.add(door);
        k.lights.push_back({dc + V3{0, 1.5f, 1.2f}, V3{1.6f, .9f, .45f}, 5, .1f});
        k.lights.push_back({dc + V3{.9f, 2.4f, .5f}, V3{1.4f, .8f, .4f}, 6, .05f});
        // Window to the left and a planter at the lower left.
        MeshData win; win.box(M4::translate({sill.x - 2.6f, 1.5f, wallZ + .14f}), {.55f, .45f, .02f}, P(rgb(0xffc77a), M_WINDOW));
        win.box(M4::translate({sill.x - 2.6f, .98f, wallZ + .22f}), {.65f, .06f, .14f}, P(SNOW, M_SNOW));
        k.add(win);
        V3 planter = k.G(120, 560);
        MeshData pl; pl.roundBox(M4::translate(planter + V3{0, .2f, 0}), {.4f, .2f, .3f}, .05f, P(rgb(0x6a3a2a), M_WOOD), 2);
        pl.append(shrub(s, 281, .35f), M4::translate(planter + V3{0, .35f, 0}));
        k.add(pl);
        if (plate == 10) {  // the wreath already hangs on the cabin door
            MeshData wr = wreath(s, .24f); k.add(wr, M4::trs(dc + V3{0, 1.75f, .12f}, Q::rx(PI / 2)));
            k.forest(-50, 50, -90, -wallZ + 6, 0, 8, 16, 101);
        }
        k.mountains(900, 2400, 400, 28);
        out->actionCenter = sill;
        break;
    }
    // ------------------------------------------------------------------ 21 Driftless town (night main street, store sign)
    case 21: {
        envWarmNight(e); e.exposure = 1.25f;
        k.terrain([](float x, float z) { return .04f * fbm2(x * .3f, z * .3f, 3, 21); });
        Rng r(21);
        const uint32_t walls[] = {0x8a3a2a, 0xd8c8a8, 0x4a5a6a, 0x9a7a4a};
        float x0 = -26;
        for (int n = 0; n < 9; n++) {
            BuildingOpts o; o.w = r.range(6, 9); o.d = 8; o.h = 3.6f; o.floors = 2; o.shopfront = true; o.brick = n % 2 == 0;
            o.wall = rgb(walls[n % 4]); o.wallMat = M_PAINT; o.seed = 2100u + uint32_t(n); o.awning = n % 2 ? rgb(0x2f5a3a) : rgb(0x8a1f1f);
            M4 t = M4::translate({x0 + o.w * .5f, 0, -12.f}); k.add(building(s, o, &k.lights, &t), t); x0 += o.w + .3f;
        }
        V3 sign = k.lens.at(400 + 112, 436 + 48, 11.6f);
        MeshData sg; sg.roundBox(M4::translate(sign), {1.1f, .45f, .05f}, .04f, P(rgb(0x1a3a2a), M_PAINT), 2);
        sg.box(M4::translate(sign + V3{0, 0, .06f}), {.9f, .25f, .01f}, P(rgb(0xf6d68a), M_LAMP));
        k.add(sg); k.lights.push_back({sign + V3{0, 0, 1}, V3{1.2f, .9f, .5f}, 6, 0});
        for (int n = 0; n < 5; n++) { M4 t = M4::translate({-14.f + n * 7, 0, -6.5f}); k.add(lamppost(s, 3.4f, &k.lights, &t), t); }
        k.mountains(1200, 2600, 300, 210);
        out->actionCenter = {0, 0, -10};
        break;
    }
    // ------------------------------------------------------------------ 1 Yellowstone Falls
    case 1: {
        envCool(e); e.sky.clouds = .55f;
        // Rim ledge in the foreground, canyon dropping to the river below, falls in the distance.
        auto H = [](float x, float z) {
            float d = -z;
            float rim = 0.06f * fbm2(x * .3f, z * .3f, 3, 1);
            float wall = std::fabs(x - 25 * std::sin(d * .004f)) - (30 + d * .12f);
            float canyonDepth = -110 * (1 - smoothstep(-10, 40, wall)) * smoothstep(14, 40, d);
            return rim + canyonDepth + 30 * smoothstep(400, 900, d) * (1 + fbm2(x * .01f, z * .01f, 3, 2));
        };
        k.stat.grid(-500, -1400, 500, 3, 200, 180, H, [](float x, float y, float z, V3 n) {
            if (y < -100) return Paint{rgb(0x2a6a6a), M_WATER};
            if (n.y < .55f) { float band = .5f + .5f * std::sin(y * .35f + noise2(x * .05f, z * .05f, 8) * 3); return Paint{mix(rgb(0xb88a4a), rgb(0xd8b878), band), M_ROCK}; }
            return Paint{SNOW, M_SNOW};
        });
        // The falls: a water sheet at the canyon head.
        MeshData falls = waterfallSheet(22, 95);
        for (auto& v : falls.v) { v.n[0] = 0; v.n[1] = 0; v.n[2] = 1; }
        k.add(falls, M4::translate({0, -108, -560}));
        out->mist.push_back({0, -108, -555});
        k.forest(-260, -40, -500, -30, 60, 10, 22, 11, [&](V3 p) { return H(p.x, p.z) > -5; });
        k.forest(40, 260, -500, -30, 60, 10, 22, 12, [&](V3 p) { return H(p.x, p.z) > -5; });
        out->actionCenter = k.G(120, 577);
        break;
    }
    // ------------------------------------------------------------------ 5-9, 15 Canyon river (5 at night)
    case 5: case 6: case 7: case 8: case 9: case 15: {
        if (plate == 5) { envBlueNight(e); e.exposure = 1.6f; } else envCool(e);
        e.climate = 0;
        auto riverX = [](float z) { float d = -z; return 6 * std::sin(d * .02f) - d * d * .0008f; };
        k.stat.grid(-260, -900, 260, 3, 180, 160, [&](float x, float z) {
            float rx = riverX(z), d = std::fabs(x - rx);
            float bank = smoothstep(7, 14, d) * (1.2f + .02f * d * d * .02f) + 60 * smoothstep(35, 120, d) * (1 + .5f * fbm2(x * .02f, z * .02f, 4, 55));
            return -.6f * (1 - smoothstep(5, 7, d)) + bank + .15f * fbm2(x * .3f, z * .3f, 3, 5);
        }, [&](float x, float y, float z, V3 n) {
            float d = std::fabs(x - riverX(z));
            if (d < 6.2f && y < -.3f) return Paint{rgb(0x40565a), M_ROCK};
            if (d < 14 && y < 1.6f) return Paint{rgb(0x8a8278) * (1 + .2f * noise2(x * 3, z * 3, 7)), M_STONE};  // gravel bars
            if (n.y < .6f) return Paint{mix(rgb(0x7a6a5a), rgb(0xa08a6a), .5f + .5f * std::sin(y * .4f)), M_ROCK};
            return Paint{SNOW, M_SNOW};
        });
        water.grid(-40, -900, 40, 3, 40, 200, [](float, float) { return -.3f; }, [&](float x, float z, float, V3) {
            return std::fabs(x - riverX(z)) < 7 ? Paint{rgb(0x2a4a4e), M_WATER} : Paint{rgb(0x40565a), M_ROCK}; });
        e.reflections = true; e.waterLevel = -.3f;
        k.forest(-200, -30, -700, -20, 70, 10, 24, 51, [&](V3 p) { return std::fabs(p.x - riverX(p.z)) > 40; });
        k.forest(30, 200, -700, -20, 70, 10, 24, 52, [&](V3 p) { return std::fabs(p.x - riverX(p.z)) > 40; });
        k.mountains(1200, 2600, 700, 5);
        if (plate == 5) {
            // The decorated treetop the sleigh climbs over (x ~ 335 px at 36 m).
            V3 top = lens.at(335, 164, 36); top.y = 0;
            k.tree({top.x, -0.5f, top.z - 1}, 7.5f, 55, .6f, true);
            for (auto& l : k.lights) l.color = l.color * 3.f;
        }
        // Permanent campfires on the gravel bar (the original's canyon rigs).
        struct Rig { int plate; float x, y, sc; };
        const Rig rigs[] = {{6, 740, 500, 1}, {8, 346.9f, 577.4f, 1.77f}, {9, 740, 559.7f, 1}, {15, 677.8f, 537.8f, .8f}};
        for (auto& r : rigs) if (r.plate == plate) {
            V3 p = lens.ground(r.x, r.y); float depth = -p.z; float w = .55f * r.sc * depth / 12.f;
            p.y = .1f; out->fires.push_back({p, clamp(w, .5f, 1.1f)});
        }
        out->actionCenter = {0, 0, -14};
        break;
    }
    // ------------------------------------------------------------------ 3 Lantern Court (lodge with a red door)
    case 3: {
        envCool(e); e.sky.horizon = {.6f, .6f, .72f};
        k.terrain([](float x, float z) { return rolling(x, z, 3, .2f); });
        BuildingOpts o; o.w = 14; o.d = 8; o.h = 3.4f; o.floors = 2; o.logs = true; o.wall = rgb(0x5a3e2a); o.door = rgb(0xb3121b); o.seed = 31; o.porch = true;
        V3 door = k.lens.at(618, 259, 27); door.y = 0;
        M4 t = M4::translate(door + V3{0, 0, -4}); k.add(building(s, o, &k.lights, &t), t);
        for (int n = 0; n < 6; n++) { M4 lp = M4::translate(door + V3{-10.f + n * 4, 0, 6}); k.add(lamppost(s, 2.6f, &k.lights, &lp), lp); }
        k.forest(-70, 70, -90, -34, 90, 9, 18, 33, [&](V3 p) { return std::fabs(p.x - door.x) > 10; });
        k.mountains(900, 2400, 420, 3);
        out->actionCenter = k.G(636, 337);
        break;
    }
    // ------------------------------------------------------------------ 14 / 17 / 19 / 12 / 16 / 18 quiet vistas
    case 14: case 17: case 19: {
        envBlueNight(e); e.aurora = true;
        bool desert = plate == 19;
        if (desert) {
            e.climate = 0; e.groundAmb = {.2f, .15f, .14f};
            k.terrain([](float x, float z) { return .8f * fbm2(x * .02f, z * .02f, 4, 19) * smoothstep(5, 60, -z) + 40 * smoothstep(300, 900, -z); },
                      [](float, float, float, V3 n) { return Paint{n.y < .7f ? rgb(0x8a5a3a) : rgb(0xb88a5a), M_STONE}; });
            for (int n = 0; n < 14; n++) { Rng r(1900u + uint32_t(n)); k.add(rock(s, 1900u + uint32_t(n), V3{r.range(2, 8), r.range(3, 12), r.range(2, 6)}, 0, M_ROCK, rgb(0x9a5a3a)), M4::translate({r.range(-200, 200), 0, -r.range(60, 400)})); }
        } else {
            k.terrain([](float x, float z) { return rolling(x, z, 14, .3f); });
            k.forest(-90, 90, -120, -20, 100, 8, 18, 140u + uint32_t(plate));
            if (plate == 14) {  // the slow beacon at (308,106): a lantern on a distant fire tower
                V3 b = lens.at(308, 106, 120);
                MeshData tw; tw.cylinder(M4::translate({b.x, 0, b.z}), .8f, .5f, b.y - .6f, P(rgb(0x4a3a2a), M_WOOD), 8);
                tw.sphere(M4::trs(b, {}, V3{1, 1, 1} * .7f), P(rgb(0xffd890), M_LAMP), 10, 8);
                k.add(tw); k.lights.push_back({b, V3{2.f, 1.4f, .7f}, 30, 0});
            }
        }
        k.mountains(900, 2600, 450, 17u + uint32_t(plate));
        break;
    }
    case 12: case 16: case 18: default: {
        if (plate == 16) { envSun(e); e.climate = .32f; } else envCool(e);
        if (plate == 18) { e.climate = 0; }
        bool snowless = plate == 18;
        k.terrain([](float x, float z) { return rolling(x, z, 12, .35f); }, snowless ? std::function<Paint(float, float, float, V3)>([](float x, float, float z, V3 n) {
            float g = noise2(x * .2f, z * .2f, 18);
            return Paint{n.y < .7f ? rgb(0x6a5a4a) : mix(rgb(0x8a7a4a), rgb(0xb8a070), .5f + .5f * g), M_FELT}; }) : nullptr);
        k.forest(-90, 90, -140, -26, plate == 12 ? 40 : 110, 8, 18, 160u + uint32_t(plate), nullptr);
        if (plate == 16) cabin(k, k.G(1000, 470) + V3{4, 0, -6}, -.5f, 6, 5, 161);
        k.mountains(700, 2600, plate == 12 ? 600.f : 420.f, 12u + uint32_t(plate));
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
