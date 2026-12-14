// The 30 photographic plates of the original, rebuilt as 3D sets. Landmarks are
// anchored with the original lens (lens.ground(px,py)), so choreography that was
// staged against a photograph lands on the right spot of the new set.
#include "world.hpp"
#include "glacier.hpp"
#include "banff_layout.hpp"
#include "rink_layout.hpp"
#include "../motion/ski_hill.hpp"
#include "../motion/sled_hill.hpp"
#include "../art/actors.hpp"
#include "../core/random.hpp"
#include "../render/backdrop.hpp"
#include <algorithm>
#include <map>
#include <mutex>
#include <tuple>

namespace wp {

namespace {
const V3 SNOW{.93f, .95f, .98f};
Paint P(V3 c, uint8_t m) { return {c, m}; }

float spruceTop(Style s) { return s == Style::Storybook ? 1.08f : 1.046f; }

// Splits a mesh's triangles into buckets (bucketOf(first index of the triangle) -> key), copying the vertices each
// bucket uses; every bucket gets its own bounds.
template <class Key, class F> std::map<Key, MeshData> splitTriangles(const MeshData& m, F&& bucketOf) {
    std::map<Key, MeshData> out;
    std::vector<const MeshData*> owner(m.v.size(), nullptr); std::vector<uint32_t> index(m.v.size());
    for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
        MeshData& dst = out[bucketOf(t)];
        uint32_t n[3];
        for (int c = 0; c < 3; c++) {
            uint32_t vi = m.i[t + size_t(c)];
            if (owner[vi] != &dst) { owner[vi] = &dst; index[vi] = uint32_t(dst.v.size()); dst.v.push_back(m.v[vi]); }
            n[c] = index[vi];
        }
        dst.tri(n[0], n[1], n[2]);
    }
    for (auto& kv : out) kv.second.computeBounds();
    return out;
}
// An emissive bulb triangle (fairy lights, catenaries, lamp globes): small and self-lit, it casts no visible shadow.
bool lampTriangle(const MeshData& m, size_t t) {
    auto lamp = [&](uint32_t vi) { uint8_t c = m.v[vi].c[3]; return c == M_LAMP || c == M_BLINKLAMP; };
    return lamp(m.i[t]) && lamp(m.i[t + 1]) && lamp(m.i[t + 2]);
}
MeshData lampPart(const MeshData& m, bool lamps) {
    auto parts = splitTriangles<int>(m, [&](size_t t) { return lampTriangle(m, t) ? 1 : 0; });
    auto it = parts.find(lamps ? 1 : 0);
    if (it == parts.end()) return {};
    return std::move(it->second);
}

// Two-pass chamfer distance transform: zero cells stay 0, the rest become metres to the nearest zero cell.
void chamfer(std::vector<float>& dist, int nx, int nz, float cell) {
    const float c1 = cell, c2 = cell * 1.4142f;
    auto D = [&](int i, int j) -> float& { return dist[size_t(j) * size_t(nx) + size_t(i)]; };
    for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) {
        float& d = D(i, j);
        if (i > 0) d = std::min(d, D(i - 1, j) + c1);
        if (j > 0) { d = std::min(d, D(i, j - 1) + c1); if (i > 0) d = std::min(d, D(i - 1, j - 1) + c2); if (i + 1 < nx) d = std::min(d, D(i + 1, j - 1) + c2); }
    }
    for (int j = nz - 1; j >= 0; j--) for (int i = nx - 1; i >= 0; i--) {
        float& d = D(i, j);
        if (i + 1 < nx) d = std::min(d, D(i + 1, j) + c1);
        if (j + 1 < nz) { d = std::min(d, D(i, j + 1) + c1); if (i + 1 < nx) d = std::min(d, D(i + 1, j + 1) + c2); if (i > 0) d = std::min(d, D(i - 1, j + 1) + c2); }
    }
}

// Where a card's people and animals stand: the choreography of every story the show plays on this set (with its
// visiting guests over many seeds, and the bear / Yeti calls on the plates that take them) is sampled over a long
// clock and every ground-level actor marks the cells round its feet. The result is a distance field (metres to the
// nearest trodden cell) on a 0.5 m grid. The set is shared by those stories, so it is shaped for all their walkers.
struct TreadField {
    static constexpr float x0 = -70, z0 = -150, cell = .5f; static constexpr int nx = 280, nz = 320;
    std::vector<float> dist;  // empty: nobody walks on this card
    std::vector<uint8_t> hit;
    float at(float x, float z) const {
        if (dist.empty()) return 1e9f;
        int i = int((x - x0) / cell), j = int((z - z0) / cell);
        return i < 0 || j < 0 || i >= nx || j >= nz ? 1e9f : dist[size_t(j) * nx + size_t(i)];
    }
};
const TreadField& treadField(int story, int plate) {
    static std::mutex mu; static std::map<int, TreadField> cache;
    std::lock_guard<std::mutex> lock(mu);
    const int variant = setVariant(plate, story), key = plate * 10 + variant;
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    TreadField& f = cache[key];
    std::vector<int> stories;
    for (auto& c : deckCards()) if (c.plate == plate && setVariant(plate, int(c.story)) == variant) stories.push_back(int(c.story));
    if (std::find(stories.begin(), stories.end(), story) == stories.end()) stories.push_back(story);
    std::vector<uint8_t> hit(size_t(TreadField::nx) * TreadField::nz, 0); bool any = false;
    auto mark = [&](float x, float z, float r) {
        int i0 = int((x - r - TreadField::x0) / TreadField::cell), i1 = int((x + r - TreadField::x0) / TreadField::cell);
        int j0 = int((z - r - TreadField::z0) / TreadField::cell), j1 = int((z + r - TreadField::z0) / TreadField::cell);
        for (int j = std::max(j0, 0); j <= std::min(j1, TreadField::nz - 1); j++) for (int i = std::max(i0, 0); i <= std::min(i1, TreadField::nx - 1); i++) {
            float cx = TreadField::x0 + (i + .5f) * TreadField::cell - x, cz = TreadField::z0 + (j + .5f) * TreadField::cell - z;
            if (cx * cx + cz * cz <= r * r) { hit[size_t(j) * TreadField::nx + size_t(i)] = 1; any = true; }
        }
    };
    const bool calls = plate == 2 || plate == 4 || plate == 26 || plate == 29 || plate == 23;
    ChoreoOut co;
    for (int story1 : stories) for (uint32_t seed = 1; seed <= 12; seed++) for (int call = 0; call < (calls ? 3 : 1); call++) for (double t = 0; t < 200; t += .5) {
        ChoreoIn ci; ci.story = story1; ci.plate = plate; ci.time = t; ci.seed = seed * 2654435761u;
        ci.bearStart = call == 1 ? 0 : -1; ci.yetiStart = call == 2 ? 0 : -1;
        choreograph(ci, co);
        for (auto& a : co.actors) {
            if (a.opacity <= .01f || std::fabs(a.world.y) > .25f || isParticleActor(a.group, a.model) || a.group == ActorGroup::Ladder || a.group == ActorGroup::Tree) continue;
            mark(a.world.x, a.world.z, .45f + .55f * a.scale);
        }
    }
    if (!any) return f;
    f.dist.assign(hit.size(), 1e9f); f.hit = hit;
    for (size_t q = 0; q < hit.size(); q++) if (hit[q]) f.dist[q] = 0;
    chamfer(f.dist, TreadField::nx, TreadField::nz, TreadField::cell);
    return f;
}

struct Kit {
    Style s; Library& lib; Lens lens; int plate;
    MeshData stat; std::vector<SetInst> inst; std::vector<LightOut> lights;
    Kit(Style st, Library& l, Lens ln, int p, int story) : s(st), lib(l), lens(ln), plate(p), eye{0, ln.eye, 0}, tread(treadField(story, p)) {}
    V3 G(float px, float py) const { return lens.ground(px, py); }
    V3 eye;  // camera position (sets with a raised camera move it)
    float lodScale = 1;  // < 1 picks coarser tree meshes sooner (dense aerial forest)
    // Ground contact: the choreography stands everyone on y = 0, so heights where this card's actors walk are
    // drawn to 0 (fully within 0.6 m, blending out by 2.5 m). Beds deeper than ~10 cm (under ice, rivers) are kept.
    const TreadField& tread;
    std::function<float(float, float)> rawGround;   // last height field passed through flat() (for the study)
    std::function<float(float, float)> flat(std::function<float(float, float)> h) {
        if (tread.dist.empty()) return h;
        rawGround = h;
        const TreadField* t = &tread;
        return [t, h](float x, float z) {
            float y = h(x, z), k = smoothstep(.6f, 2.5f, t->at(x, z));
            return mix(y, y * k, smoothstep(-.25f, -.1f, y));
        };
    }

    // part 0: the whole tree; 1: without its bulbs; 2: only its bulbs (lit trees draw 1 casting shadows, 2 not).
    const GpuMesh* spruceMesh(int v, int lit = 0, float snow = .75f, int detail = 2, int part = 0) {
        std::string key = "spruce" + std::to_string(v) + (lit ? "L" + std::to_string(lit) : "") + std::to_string(int(snow * 10)) + (detail < 2 ? "d" + std::to_string(detail) : "")
                        + (part ? "/" + std::to_string(part) : "");
        return lib.mesh(key, s, [v, lit, snow, detail, part](Style st) {
            MeshData m = spruce(st, 1000u + uint32_t(v), 10.f, snow, 0, lit, nullptr, nullptr, detail);
            return part ? lampPart(m, part == 2) : m;
        });
    }
    // Mesh detail for a tree of height h at p: full when it stands tall in the picture, coarser far away.
    int lod(V3 p, float h) const { float px = lodScale * h * lens.focal / std::max(length(p + V3{0, h * .5f, 0} - eye), 1.f); return px > 160 ? 2 : px > 50 ? 1 : 0; }
    // squash < 1 flattens the tree along the line to the lens (photo trees: the original's tree cards had no depth);
    // the picture's silhouette is unchanged.
    void tree(V3 p, float h, uint32_t seed, float snow = .75f, int lit = 0, V3 tint = {1, 1, 1}, float wide = 1, float squash = 1) {
        // Trees are real trees cut out of photographs (textures/trees) on cards turned to the lens (which never
        // moves); lit Christmas trees and the photo firs (the Yeti seats stars on them, the bears bend round them)
        // stay 3D.
        if (photoCards && !lit && squash == 1 && cardTree(p, h, seed, snow, tint, wide)) {
            SetObstacle ob{SetObstacle::Trunk, p, .035f * h * wide, -1, 0, 0, {}, {}};
            obstacles.push_back(ob);
            ob.kind = SetObstacle::Boughs; ob.r = .3f * h * wide; obstacles.push_back(ob);
            return;
        }
        SetInst i; i.mesh = spruceMesh(int(seed % 6), lit, snow, lod(p, h)); float k = h / 10.f;
        float yaw = hash01(seed) * TAU, vert = hashRange(seed + 1, .92f, 1.08f);
        i.m = M4::trs(p, Q::ry(yaw), {k * wide, k * vert, k * wide});
        if (squash != 1) {
            float facing = std::atan2(eye.x - p.x, eye.z - p.z);
            i.m = M4::translate(p) * M4::rotate(Q::ry(facing)) * M4::scale({1, 1, squash}) * M4::rotate(Q::ry(-facing)) * M4::translate(p * -1) * i.m;
        }
        i.tint = tint; i.var = hash01(seed + 7);
        if (lit) {
            SetInst bulbs = i; bulbs.mesh = spruceMesh(int(seed % 6), lit, snow, lod(p, h), 2); bulbs.shadow = false;
            i.mesh = spruceMesh(int(seed % 6), lit, snow, lod(p, h), 1);
            inst.push_back(bulbs);
        }
        inst.push_back(i);
        SetObstacle ob{SetObstacle::Trunk, p, .035f * h * wide, int(seed % 6), k * wide, k * vert, i.m, inverseAffine(i.m)};
        obstacles.push_back(ob);
        ob.kind = SetObstacle::Boughs; ob.r = .3f * h * wide; obstacles.push_back(ob);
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
    // Photo tree: a young fir standing in for one of the original's tree cards. Its leader tip is at .99 * height
    // (the Yeti seats stars there), so the random height jitter of tree() is cancelled; aspect is the card's
    // width / height (the original's forest_check extents), which sets the bough spread. It is 75 % as deep as wide
    // toward the lens: the cards were flat, and the routes pass them at 0.6-1 m.
    void photoTree(float px, float py, float h, float aspect, uint32_t seed, int lit = 0) {
        float vert = hashRange(seed + 1, .92f, 1.08f), natural = 2 * (s == Style::Miniature ? .30f : .33f) * .99f / spruceTop(s);
        tree(G(px, py), .99f * h / spruceTop(s) / vert, seed, .8f, lit, {1, 1, 1}, aspect / natural * vert, .75f);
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
    bool photoCards = true;
    // A photographed tree of height h standing at p (false if the cards are missing). Heavy snow picks the rimed firs,
    // light snow the green spruce; the card is mirrored at random and its tip is at height h.
    bool cardTree(V3 p, float h, uint32_t seed, float snow, V3 tint, float wide) {
        int n = 0; const TreeCard* cards = treeCards(n);
        int pick[16], np = 0;
        // Winter: the rimed firs, unless the set asks for nearly bare boughs (the green pair is dark at night).
        bool rimed = snow > .15f;
        for (int q = 0; q < n && np < 16; q++) if (cards[q].rimed == rimed) pick[np++] = q;
        if (!np) return false;
        int layer = pick[shuffleKey(seed * 2654435761u) % uint32_t(np)];
        const TreeCard& c = cards[layer];
        std::string key = "phototree" + std::to_string(layer);
        const GpuMesh* m = lib.mesh(key, s, [layer](Style) {
            MeshData q; Paint pt{{1, 1, 1}, M_PHOTOTREE}; float z = float(layer);
            uint32_t a = q.add({-.5f, 0, z}, {0, 0, 1}, pt), b = q.add({.5f, 0, z}, {0, 0, 1}, pt);
            uint32_t d = q.add({.5f, 1, z}, {0, 0, 1}, pt), e = q.add({-.5f, 1, z}, {0, 0, 1}, pt);
            q.quad(a, b, d, e); q.computeBounds(); return q;
        });
        float H = h * hashRange(seed + 1, .92f, 1.08f) / c.tip, W = H * .5f * wide * (shuffleKey(seed + 3) & 1 ? 1.f : -1.f);
        float facing = std::atan2(eye.x - p.x, eye.z - p.z);
        SetInst i; i.mesh = m; i.shadow = false; i.var = hash01(seed + 7);
        i.m = M4::translate(p - V3{0, .08f * H, 0}) * M4::rotate(Q::ry(facing)) * M4::scale({W, H, .001f});
        // Rimed firs are lit by the sun in their photograph: keep them nearer the set's snow; the green ones take the
        // set's forest tint (night blue, frost) a little.
        i.tint = mix(V3{1, 1, 1}, tint, rimed ? .3f : .6f);
        inst.push_back(i);
        treeBlobs.push_back({p.x, p.z, std::max(.8f, .24f * H * wide * c.width)});
        return true;
    }
    struct BlobShadow { float x, z, r; };
    std::vector<BlobShadow> treeBlobs;
    // True when a tree at p would not cover the middle of the picture (near trees only at the frame edges).
    bool clearView(V3 p, float nearDepth, float lo = 230, float hi = 1050) const {
        if (-p.z > nearDepth) return true;
        float px = 640 + p.x * lens.focal / std::max(-p.z, .1f); return px < lo || px > hi;
    }  // night sets: dark, lightly snowed backdrop forests
    void add(const MeshData& m, const M4& t = {}) { stat.append(m, t); solid(m, t); }
    // Study: trees are obstacles (tree()); every other placed piece marks the cells its triangles cover where they
    // reach into the walking band (0.15-1.5 m).
    std::vector<SetObstacle> obstacles;
    std::vector<uint8_t> solidHit;
    void solid(const MeshData& m, const M4& t) {
        if (!gSetStudy || m.v.empty()) return;
        using F = SolidField;
        if (solidHit.empty()) solidHit.assign(size_t(F::nx) * F::nz, 0);
        std::vector<V3> w(m.v.size());
        for (size_t q = 0; q < m.v.size(); q++) w[q] = t.point({m.v[q].p[0], m.v[q].p[1], m.v[q].p[2]});
        auto segD = [](float px, float pz, V3 a, V3 b) {
            float dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
            float u = l2 > 1e-12f ? clamp(((px - a.x) * dx + (pz - a.z) * dz) / l2, 0.f, 1.f) : 0.f;
            float ex = a.x + dx * u - px, ez = a.z + dz * u - pz; return std::sqrt(ex * ex + ez * ez);
        };
        for (size_t q = 0; q + 2 < m.i.size(); q += 3) {
            V3 a = w[m.i[q]], b = w[m.i[q + 1]], c = w[m.i[q + 2]];
            if (std::max(a.y, std::max(b.y, c.y)) < .15f || std::min(a.y, std::min(b.y, c.y)) > 1.5f) continue;
            int i0 = std::max(0, int((std::min(a.x, std::min(b.x, c.x)) - F::x0) / F::cell) - 1), i1 = std::min(F::nx - 1, int((std::max(a.x, std::max(b.x, c.x)) - F::x0) / F::cell) + 1);
            int j0 = std::max(0, int((std::min(a.z, std::min(b.z, c.z)) - F::z0) / F::cell) - 1), j1 = std::min(F::nz - 1, int((std::max(a.z, std::max(b.z, c.z)) - F::z0) / F::cell) + 1);
            if (i0 > i1 || j0 > j1 || (i1 - i0) * (j1 - j0) > 400000) continue;
            float area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
            for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
                float px = F::x0 + (i + .5f) * F::cell, pz = F::z0 + (j + .5f) * F::cell;
                float e0 = (b.x - a.x) * (pz - a.z) - (px - a.x) * (b.z - a.z), e1 = (c.x - b.x) * (pz - b.z) - (px - b.x) * (c.z - b.z), e2 = (a.x - c.x) * (pz - c.z) - (px - c.x) * (a.z - c.z);
                bool inside = std::fabs(area) > 1e-9f && (area > 0 ? (e0 >= 0 && e1 >= 0 && e2 >= 0) : (e0 <= 0 && e1 <= 0 && e2 <= 0));
                if (inside || std::min(segD(px, pz, a, b), std::min(segD(px, pz, b, c), segD(px, pz, c, a))) <= F::cell * .71f) solidHit[size_t(j) * F::nx + size_t(i)] = 1;
            }
        }
    }
    // Snow ground: a dense near grid and a coarse far grid.
    std::function<float(float, float)> terrainHeight;
    void terrain(std::function<float(float, float)> h, std::function<Paint(float, float, float, V3)> paint = nullptr,
                 float nearX = 60, float nearZ = 90, float farX = 900, float farZ = 2600) {
        terrainHeight = h;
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
void envCanyonNight(SetEnv& e) {  // black desert sky; walls in moonlight (grey-brown, snow on the ledges), the beach lit by the tree and the fire
    e.sunDir = normalize({-.45f, .7f, .55f}); e.sunColor = V3{.66f, .62f, .72f} * .95f;
    e.skyAmb = {.07f, .065f, .09f}; e.groundAmb = {.07f, .055f, .055f}; e.rim = {.35f, .3f, .4f};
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
Paint snowPaint(float, float, float, V3 n) { return n.y < .55f ? Paint{rgb(0x6a6662), M_CLIFF} : Paint{SNOW, M_SNOW}; }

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
// Point in polygon (even-odd), for zones traced on a photograph in pixels.
bool inPoly(V2 p, const std::vector<V2>& poly) {
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if ((poly[i].y > p.y) != (poly[j].y > p.y) && p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x) in = !in;
    return in;
}

// Smooth triangular architectural pediment / alpine gable prism (zero jagged stair-steps!),
// centred at (cx, yBase, zCenter) with base width 2*halfW along x, height H along y, and thickness thick along z.
void addTriPediment(MeshData& m, float cx, float yBase, float zCenter, float halfW, float H, float thick,
                    Paint faceP, Paint rakeP, bool snowCap = true) {
    const float zf = zCenter + thick * .5f, zb = zCenter - thick * .5f;
    // Front & back triangular faces.
    uint32_t fl = m.add({cx - halfW, yBase, zf}, {0, 0, 1}, faceP);
    uint32_t fr = m.add({cx + halfW, yBase, zf}, {0, 0, 1}, faceP);
    uint32_t ft = m.add({cx, yBase + H, zf}, {0, 0, 1}, faceP);
    m.tri(fl, fr, ft);
    uint32_t bl = m.add({cx - halfW, yBase, zb}, {0, 0, -1}, faceP);
    uint32_t br = m.add({cx + halfW, yBase, zb}, {0, 0, -1}, faceP);
    uint32_t bt = m.add({cx, yBase + H, zb}, {0, 0, -1}, faceP);
    m.tri(br, bl, bt);
    // Smooth angled raking cornice fascia boards & optional snow drift along both slopes!
    float slopeLen = std::sqrt(halfW * halfW + H * H) + .12f;
    float ang = std::atan2(H, halfW);
    for (int sd = -1; sd <= 1; sd += 2) {
        V3 mid{cx + sd * halfW * .5f, yBase + H * .5f + .03f, zCenter + .03f};
        M4 rm = M4::trs(mid, Q::rz(-sd * ang));
        m.box(rm, {slopeLen * .5f, .065f, thick * .5f + .06f}, rakeP);
        if (snowCap) {
            V3 sm = mid + V3{sd * .02f, .095f, .01f};
            m.roundBox(M4::trs(sm, Q::rz(-sd * ang)), {slopeLen * .5f + .02f, .048f, thick * .5f + .05f}, .032f, P(SNOW, M_SNOW), 2);
        }
    }
}

// Recessed photorealistic multi-pane architectural window (replaces flat neon-yellow sticker boxes!).
// Placed on a +z-facing wall at z = zWall; builds projecting stone sill, timber frame, dark interior recess,
// muted graduated warm tungsten interior glow with curtain header, crisp muntin grid, and optional shutters.
void addArchWindow(MeshData& m, float cx, float cy, float zWall, float hw, float hh,
                   V3 frameCol, Paint sillP, Paint lintelP, V3 glowCol, int panesX, int panesY,
                   bool shutters = false, V3 shutterCol = {}, bool roundArch = false) {
    // Projecting outer trim surround (4 casing strips framing a recessed interior cavity).
    const float fw = .065f, fd = .055f;
    m.box(M4::translate({cx - hw - fw * .5f, cy, zWall + fd * .5f}), {fw * .5f, hh + fw, fd * .5f}, P(frameCol, M_BENCHWOOD));
    m.box(M4::translate({cx + hw + fw * .5f, cy, zWall + fd * .5f}), {fw * .5f, hh + fw, fd * .5f}, P(frameCol, M_BENCHWOOD));
    if (!roundArch)
        m.box(M4::translate({cx, cy + hh + fw * .5f, zWall + fd * .5f}), {hw + fw, fw * .5f, fd * .5f}, P(frameCol, M_BENCHWOOD));
    m.box(M4::translate({cx, cy - hh - fw * .5f, zWall + fd * .5f}), {hw + fw, fw * .5f, fd * .5f}, P(frameCol, M_BENCHWOOD));

    // Recessed warm amber interior glass (lower lit zone + slightly darker curtain/ceiling upper band so it reads with room depth!).
    m.box(M4::translate({cx, cy - hh * .12f, zWall + .018f}), {hw, hh * .86f, .012f}, P(glowCol, M_WINDOW));
    m.box(M4::translate({cx, cy + hh * .66f, zWall + .024f}), {hw, hh * .32f, .012f}, P(glowCol * .52f, M_WINDOW));
    // Subtle dark drapery hints at top corners of the room.
    for (int sd = -1; sd <= 1; sd += 2)
        m.box(M4::translate({cx + sd * (hw * .78f), cy + hh * .15f, zWall + .030f}), {hw * .20f, hh * .78f, .008f}, P(frameCol * .45f, M_CLOTH));

    // Crisp timber meeting rail & muntin bars.
    for (int r = 1; r < panesY; r++) {
        float y = mix(cy - hh, cy + hh, r / float(panesY));
        bool mid = (r * 2 == panesY);
        m.box(M4::translate({cx, y, zWall + .046f}), {hw + .01f, mid ? .026f : .014f, .018f}, P(frameCol, M_BENCHWOOD));
    }
    for (int c = 1; c < panesX; c++) {
        float x = mix(cx - hw, cx + hw, c / float(panesX));
        m.box(M4::translate({x, cy, zWall + .044f}), {.014f, hh + .01f, .016f}, P(frameCol, M_BENCHWOOD));
    }

    // Dressed stone sill projecting forward with crisp snow lip.
    m.box(M4::translate({cx, cy - hh - fw - .045f, zWall + .095f}), {hw + fw + .07f, .052f, .10f}, sillP);
    m.roundBox(M4::translate({cx, cy - hh - fw + .018f, zWall + .115f}), {hw + fw + .04f, .026f, .065f}, .018f, P(SNOW, M_SNOW), 1);

    if (roundArch) {
        // Semicircular fanlight arch with radial dressed cut-limestone voussoir blocks & central keystone!
        const int nV = 11;
        const float rIn = hw, rOut = hw + .17f;
        // Fanlight glazed semicircle & radial mullions.
        for (int k = 0; k < 8; k++) {
            float a0 = PI * (k / 8.f), a1 = PI * ((k + 1) / 8.f);
            uint32_t c0 = m.add({cx, cy + hh, zWall + .022f}, {0, 0, 1}, P(glowCol * .62f, M_WINDOW));
            uint32_t v0 = m.add({cx + std::cos(a0) * rIn, cy + hh + std::sin(a0) * rIn, zWall + .022f}, {0, 0, 1}, P(glowCol * .50f, M_WINDOW));
            uint32_t v1 = m.add({cx + std::cos(a1) * rIn, cy + hh + std::sin(a1) * rIn, zWall + .022f}, {0, 0, 1}, P(glowCol * .50f, M_WINDOW));
            m.tri(c0, v0, v1);
        }
        m.box(M4::translate({cx, cy + hh, zWall + .048f}), {hw + .02f, .028f, .022f}, P(frameCol, M_BENCHWOOD));
        for (int k = 1; k < 4; k++) {
            float a = PI * (k / 4.f);
            V3 dir{std::cos(a), std::sin(a), 0};
            m.box(M4::trs({cx + dir.x * rIn * .5f, cy + hh + dir.y * rIn * .5f, zWall + .046f}, Q::rz(a)), {rIn * .5f, .014f, .016f}, P(frameCol, M_BENCHWOOD));
        }
        for (int k = 0; k < nV; k++) {
            float a = PI * ((k + .5f) / float(nV));
            bool key = (k == nV / 2);
            float rm = (rIn + rOut) * .5f + (key ? .03f : 0.f);
            float bw = (rOut - rIn) * .5f + (key ? .035f : 0.f);
            float arcW = (PI * rm / nV) * .46f;
            V3 vp{cx + std::cos(a) * rm, cy + hh + std::sin(a) * rm, zWall + (key ? .095f : .072f)};
            m.box(M4::trs(vp, Q::rz(a)), {bw, arcW, key ? .095f : .072f}, lintelP);
        }
    } else {
        // Dressed stone lintel + subtle central keystone.
        m.box(M4::translate({cx, cy + hh + fw + .06f, zWall + .075f}), {hw + fw + .06f, .068f, .085f}, lintelP);
        m.box(M4::translate({cx, cy + hh + fw + .075f, zWall + .095f}), {.085f, .095f, .095f}, lintelP);
    }

    if (shutters) {
        const float sw = std::min(.30f, hw * .68f);
        for (int sd = -1; sd <= 1; sd += 2) {
            float sx = cx + sd * (hw + fw + sw * .5f + .02f);
            m.box(M4::translate({sx, cy, zWall + .042f}), {sw * .5f, hh + .02f, .024f}, P(shutterCol, M_PAINT));
            // Horizontal louver slats for crisp shutter detail.
            for (int sl = -3; sl <= 3; sl++)
                m.box(M4::translate({sx, cy + sl * (hh * .24f), zWall + .062f}), {sw * .40f, .018f, .012f}, P(shutterCol * .72f, M_PAINT));
        }
    }
}

// A log cabin (front faces +z), optionally with porch light.
void cabin(Kit& k, V3 at, float yaw, float w, float d, uint32_t seed, bool lit = true, bool outline = false) {
    BuildingOpts o; o.w = w; o.d = d; o.h = 2.6f; o.logs = true; o.wall = rgb(0x6a4a32); o.roof = rgb(0x3a2e28); o.seed = seed; o.lit = lit; o.door = rgb(0x4a2e1e); o.outline = outline;
    M4 t = M4::trs(at, Q::ry(yaw)); k.add(building(k.s, o, &k.lights, &t), t);
}
} // namespace

float SetData::sampleGround(float x, float z, V3& outN) const {
    if (groundH.size() != size_t(gnx) * size_t(gnz)) {
        outN = {0.f, 1.f, 0.f};
        return 0.f;
    }
    auto atIdx = [&](int i, int j) -> float {
        i = std::clamp(i, 0, gnx - 1);
        j = std::clamp(j, 0, gnz - 1);
        return groundH[size_t(j) * size_t(gnx) + size_t(i)];
    };
    auto evalH = [&](float qx, float qz) -> float {
        float fx = clamp((qx - gx0) / gCell, 0.f, float(gnx - 1) - 1e-4f);
        float fz = clamp((qz - gz0) / gCell, 0.f, float(gnz - 1) - 1e-4f);
        int i = int(fx), j = int(fz);
        float tx = fx - float(i), tz = fz - float(j);
        float h00 = atIdx(i, j), h10 = atIdx(i + 1, j), h01 = atIdx(i, j + 1), h11 = atIdx(i + 1, j + 1);
        return mix(mix(h00, h10, tx), mix(h01, h11, tx), tz);
    };
    float y = evalH(x, z);
    float hx = (evalH(x + .25f, z) - evalH(x - .25f, z)) * 2.f;
    float hz = (evalH(x, z + .25f) - evalH(x, z - .25f)) * 2.f;
    outN = normalize(V3{-hx, 1.f, -hz});
    return y;
}

std::unique_ptr<SetData> buildSet(int plate, int story, Style s, Library& lib, Gpu& gpu, bool highDetail) {
    auto out = std::make_unique<SetData>();
    Lens lens = upstreamLens(story, plate);
    Kit k(s, lib, lens, plate, story);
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
        e.sky.zenith = {.2f, .3f, .55f}; e.sky.horizon = {.78f, .8f, .88f}; e.sky.groundHaze = {.74f, .76f, .84f};
        e.sky.sunDir = normalize({.345f, .16f, -1}); e.sky.sunColor = {2.6f, 1.7f, 1.2f}; e.sky.sunSize = .9f; e.sky.sunGlow = .55f; e.sky.clouds = .15f; e.sky.cloudShade = .5f;
        e.fog = {{.74f, .76f, .84f}, .0018f, .015f, 30}; e.exposure = .82f; e.bloom = .6f;
        e.reflections = true; e.waterLevel = -.24f;
        // Near snow bank (sastrugi) conformal to bankEdge(x) so the ice shelf has an organic curve with zero
        // grid stair-stepping, ending in a bevelled icy overhang and wet blue-grey shelf face into the ocean.
        auto bankEdge = [](float x) {
            return -11.2f - 1.2f * std::sin(x * .21f) - .6f * std::sin(x * .53f + 1.f)
                   - .32f * std::sin(x * 1.15f + .4f) - .16f * std::cos(x * 2.4f);
        };
        {
            const int nx = 180, nz = 84;
            const float x0 = -46.f, x1 = 46.f;
            auto hFlat = k.flat([&](float x, float z) {
                float sastrugi = .065f * std::sin(x * 1.1f + z * .35f + 2 * noise2(x * .3f, z * .3f, 3)) * smoothstep(-3, -6, z);
                return .055f * fbm2(x * .2f, z * .2f, 3, 5) + sastrugi;
            });
            k.terrainHeight = hFlat;
            auto sampleBank = [&](int ix, int iz, V3& pos, Paint& pt) {
                float fx = ix / float(nx), fz = iz / float(nz);
                float x = mix(x0, x1, fx);
                float edge = bankEdge(x);
                // fz in [0, 0.84]: snowy terrace from z = +3 to z = edge; [0.84, 1.0]: bevelled icy shelf lip down to y = -0.80.
                float z, y;
                if (fz <= 0.84f) {
                    float u = fz / 0.84f;
                    z = mix(3.f, edge, u);
                    float lip = .035f * std::exp(-std::pow((u - 0.94f) / 0.06f, 2.f));
                    y = hFlat(x, z) + lip;
                    float edgeSnow = smoothstep(0.92f, 1.0f, u);
                    pt = edgeSnow > 0.45f ? Paint{mix(SNOW, rgb(0xb8d4e4), (edgeSnow - .45f) * 1.4f), M_SNOW} : Paint{SNOW, M_SNOW};
                } else {
                    float u = (fz - 0.84f) / 0.16f;
                    float shelfOut = 0.72f * u;
                    z = edge - shelfOut;
                    float topY = hFlat(x, edge) + .02f;
                    // Rounded snow-ice lip curving down into translucent wet blue-grey ice below water level.
                    float drop = u * u * (3.f - 2.f * u);
                    y = mix(topY, -.78f, drop) + .025f * noise2(x * 1.9f, u * 4.f, 23);
                    if (u < 0.24f) pt = Paint{mix(SNOW * .96f, rgb(0xa8cce0), u / .24f), M_SNOW};
                    else {
                        float wet = smoothstep(0.24f, 0.72f, u);
                        pt = Paint{mix(rgb(0x88b8cc), rgb(0x365e74), wet), M_ICE};
                    }
                }
                pos = {x, y, z};
            };
            std::vector<V3> pts(size_t((nx + 1) * (nz + 1)));
            std::vector<Paint> pnts(pts.size());
            for (int iz = 0; iz <= nz; iz++) for (int ix = 0; ix <= nx; ix++) {
                size_t idx = size_t(iz * (nx + 1) + ix);
                sampleBank(ix, iz, pts[idx], pnts[idx]);
            }
            uint32_t base = uint32_t(k.stat.v.size());
            for (int iz = 0; iz <= nz; iz++) for (int ix = 0; ix <= nx; ix++) {
                int iL = std::max(0, ix - 1), iR = std::min(nx, ix + 1);
                int jD = std::max(0, iz - 1), jU = std::min(nz, iz + 1);
                V3 dx = pts[size_t(iz * (nx + 1) + iR)] - pts[size_t(iz * (nx + 1) + iL)];
                V3 dz = pts[size_t(jU * (nx + 1) + ix)] - pts[size_t(jD * (nx + 1) + ix)];
                V3 n = normalize(cross(dz, dx));
                if (n.y < 0 && iz <= int(nz * 0.84f)) n = n * -1.f;
                size_t idx = size_t(iz * (nx + 1) + ix);
                k.stat.add(pts[idx], n, pnts[idx]);
            }
            for (int iz = 0; iz < nz; iz++) for (int ix = 0; ix < nx; ix++) {
                uint32_t a = base + uint32_t(iz * (nx + 1) + ix), b = a + uint32_t(nx + 1);
                k.stat.quad(a, a + 1, b + 1, b);
            }
        }
        // Low pancake/slush ice rafts floating naturally along the shelf edge + distant pack-ice floes flanking the
        // open ocean lead (keeping whale corridor z -24..-18 and center vista clear so waves run to the horizon).
        struct FloeRec { float x, z, r; };
        std::vector<FloeRec> floes;
        Rng r(23);
        for (int n = 0; n < 38; n++) {
            float x = r.range(-36, 36);
            float z = bankEdge(x) - r.range(0.55f, 3.2f);
            float R = r.range(0.55f, 1.55f);
            float thick = r.range(0.06f, 0.11f);
            k.add(iceFloe(s, 2300u + uint32_t(n), R, thick, 0.85f), M4::trs({x, -.24f - thick * .45f, z}, Q::ry(r.range(0, 6))));
            floes.push_back({x, z, R});
        }
        for (int n = 0; n < 34; n++) {
            float z = -mix(28.f, 120.f, r.uni()), x = r.range(-120, 120), R = r.range(2.2f, 7.5f);
            // Keep central open ocean vistas & whale surfacing corridor clear so ocean waves run cleanly to horizon.
            if (std::fabs(x) - R < 24.f && z > -55.f) continue;
            if (std::fabs(x) - R < 14.f) continue;
            k.add(iceFloe(s, 230u + uint32_t(n), R, .38f), M4::trs({x, -.28f, z}, Q::ry(r.range(0, 6))));
            floes.push_back({x, z, R});
        }
        // Live 3D Arctic Ocean extending all the way to the horizon (z = -8 to -3000) with non-linear Z spacing so
        // near/mid-field Gerstner waves have fine vertex resolution while far swells reach the horizon smoothly.
        {
            const int nx = 144, nz = 96;
            uint32_t base = uint32_t(water.v.size());
            for (int iz = 0; iz <= nz; iz++) {
                float fz = iz / float(nz);
                float z = -8.f - 2992.f * std::pow(fz, 2.85f);
                float halfSpan = 38.f + (-z) * 0.96f;
                for (int ix = 0; ix <= nx; ix++) {
                    float fx = ix / float(nx) * 2.f - 1.f;
                    float x = fx * halfSpan;
                    float shoreD = std::max(0.f, bankEdge(x) - z);
                    float floeFoam = 0.f;
                    if (-z < 140.f) {
                        for (const auto& fl : floes) {
                            float dd = std::hypot(x - fl.x, z - fl.z) - fl.r;
                            if (dd < 2.5f) floeFoam = std::max(floeFoam, sat(1.f - std::max(dd, 0.f) / 1.8f));
                        }
                    }
                    uint32_t vid = water.add({x, -.24f, z}, {0, 1, 0}, {rgb(0x16283e), M_WATER});
                    setOceanWave(water.v[vid], shoreD, floeFoam);
                }
            }
            for (int iz = 0; iz < nz; iz++) for (int ix = 0; ix < nx; ix++) {
                uint32_t a = base + uint32_t(iz * (nx + 1) + ix), b = a + uint32_t(nx + 1);
                water.quad(a, a + 1, b + 1, b);
            }
        }
        // The sky above the horizon: the US Fish and Wildlife Service's Chukchi Sea sky/clouds photograph (public
        // domain), aligned to the lens horizon (row 243) so the live 3D ocean waves below cover to the horizon and
        // mirror the sunlit Arctic sky above.
        e.backdrop = {2, 0, 243 - 1240 * 2560.f / 3840 * .5f, .5f, 1.f, {1.08f, .98f, .95f}, 1.f};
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
                  [](float x, float, float z, V3) { return noise2(x * .3f, z * .3f, 14) > .2f ? Paint{SNOW * .85f, M_SNOW} : Paint{rgb(0x4a4448), M_PAVING}; });
        water.grid(-halfW - 2, back - .5f, halfW + 2, 4, 120, 70, [](float, float) { return .01f; }, [=](float x, float, float z, V3) {
            return inRink(x, z) ? Paint{rgb(0xc4bcec), M_ICE} : Paint{rgb(0x4a4448), M_PAVING};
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
        // Market huts glowing under the trees (shared deterministic positions with choreo.cpp via kRinkStalls).
        for (size_t n = 0; n < kRinkStalls.size(); n++) {
            const auto& st = kRinkStalls[n];
            V3 p = plaza(st.px, st.depth);
            M4 t = M4::trs(p, Q::ry(st.yaw));
            k.add(marketStall(s, rgb(st.canopyHex), st.seed, &k.lights, &t, highDetail), t);
        }
        // Two white plaza lamps + warm promenade fill lights so skaters' spectators & street walkers read warmly.
        { V3 p = plaza(345, 24); M4 t = M4::translate(p); k.add(lamppost(s, 3.6f, &k.lights, &t, {1.5f, 1.45f, 1.35f}), t); }
        { V3 p = plaza(800, 22); M4 t = M4::translate(p); k.add(lamppost(s, 3.3f, &k.lights, &t, {1.5f, 1.45f, 1.35f}), t); }
        k.lights.push_back({{-9.5f, 2.8f, -19.5f}, V3{1.45f, 1.02f, .55f} * .95f, 11.f, .03f});
        k.lights.push_back({{ 0.5f, 2.8f, -19.5f}, V3{1.45f, 1.02f, .55f} * .95f, 11.f, .03f});
        k.lights.push_back({{10.5f, 2.8f, -19.5f}, V3{1.45f, 1.02f, .55f} * .95f, 11.f, .03f});

        // City facades closing the plaza: rich historic Beaux-Arts / Victorian / Limestone blocks on Ultra-High!
        for (int n = 0; n < 9; n++) {
            float bw = r.range(10.8f, 15.6f), bd = 12.f, fh = 3.25f;
            int floors = 4 + int(r.below(3));
            bool isBrick = r.uni() < .58f;
            float bx = -60.f + n * 14.2f + r.range(-1.6f, 1.6f);
            float bz = -47.5f - r.range(0.f, 6.5f);
            uint32_t bseed = 1340u + uint32_t(n);
            M4 t = M4::translate({bx, 0, bz});
            if (!highDetail) {
                BuildingOpts o; o.w = bw; o.d = bd; o.h = fh; o.floors = floors; o.brick = isBrick;
                o.wall = rgb(n % 2 ? 0x4a3a34 : 0x5a4a40); o.wallMat = M_STONE; o.flatRoof = true; o.chimney = false; o.wreath = false; o.seed = bseed;
                k.add(building(s, o, nullptr, &t), t);
            } else {
                // Ultra-High metropolitan heritage city facade: rusticated limestone/Rundle ground arcade with lit
                // mullioned boutique shopfronts & striped awnings, dressed stone belt courses & pilasters, recessed
                // multi-pane sash & arched windows with warm interiors, wrought-iron Juliet balconies, and varied
                // slate mansard / pedimented rooflines with dormers, chimneys & festive eave outline bulbs!
                MeshData bm; Rng br(bseed);
                const float H = fh * float(floors), zf = bd * .5f, gfH = 3.75f;
                const int arch = n % 3; // 0: Beaux-Arts limestone + mansard, 1: Victorian brick + pediment, 2: Stone + arched top story
                const V3 lime = rgb(0xc4b8a2), darkStone = rgb(0x5e6068), cedar = rgb(0x3a261a), iron = rgb(0x1c1e22), slate = rgb(0x262a32);
                const V3 wallCol = arch == 0 ? rgb(0xbcb09a) : (arch == 1 ? (n & 1 ? rgb(0x6e2e24) : rgb(0x5e2820)) : rgb(0x7c746c));
                const uint8_t wallMat = arch == 0 ? M_LIMESTONE : (arch == 1 ? M_BRICK : M_RUNDLESTONE);
                const V3 warmWin = rgb(0xd48e44), warmShop = rgb(0xe09848);
                const V3 awnCol = (n % 3 == 0) ? rgb(0x7a1e24) : (n % 3 == 1) ? rgb(0x1d4c32) : rgb(0x243852);

                // Main masonry volume + rusticated ground-floor stone base & projecting belt courses
                bm.box(M4::translate({0, H * .5f, 0}), {bw * .5f, H * .5f, bd * .5f}, P(wallCol, wallMat));
                bm.box(M4::translate({0, gfH * .5f, zf + .04f}), {bw * .5f + .04f, gfH * .5f, .08f}, P(arch == 1 ? lime * .85f : darkStone, arch == 1 ? M_LIMESTONE : M_RUNDLESTONE));
                bm.box(M4::translate({0, gfH + .08f, zf + .10f}), {bw * .5f + .12f, .12f, .16f}, P(lime, M_LIMESTONE));

                // Corner rusticated stone quoins & vertical structural pilasters
                for (int sd = -1; sd <= 1; sd += 2) {
                    bm.box(M4::translate({sd * (bw * .5f - .18f), H * .5f, zf + .05f}), {.22f, H * .5f, .10f}, P(lime * .92f, M_LIMESTONE));
                    for (int q = 0; q < int(H / .65f); q++) {
                        float qy = .35f + q * .65f;
                        float qw = (q & 1) ? .28f : .18f;
                        bm.box(M4::translate({sd * (bw * .5f - qw + .04f), qy, zf + .09f}), {qw, .14f, .06f}, P(lime, M_LIMESTONE));
                    }
                }

                // Ground-floor illuminated boutique shopfront bays, striped snow-dusted awnings & central arched doorway
                const int nShopBays = std::max(2, int(bw / 3.8f));
                for (int sb = 0; sb < nShopBays; sb++) {
                    float sx = -bw * .5f + bw * (sb + .5f) / float(nShopBays);
                    float bayW = (bw / float(nShopBays)) * .74f;
                    if (sb == nShopBays / 2 && nShopBays >= 3) {
                        // Grand recessed arched building entrance with transom fanlight & holiday wreath
                        bm.box(M4::translate({sx, 1.32f, zf + .08f}), {.62f, 1.32f, .06f}, P(cedar, M_BENCHWOOD));
                        bm.box(M4::translate({sx, 1.75f, zf + .11f}), {.42f, .68f, .02f}, P(warmShop * .65f, M_WINDOW));
                        MeshData wr = wreath(s, .28f);
                        bm.append(wr, M4::trs({sx, 1.85f, zf + .16f}, Q::rx(PI / 2)));
                    } else {
                        bm.box(M4::translate({sx, 1.72f, zf + .08f}), {bayW * .5f, .92f, .03f}, P(warmShop * .62f, M_WINDOW));
                        bm.box(M4::translate({sx, .62f, zf + .11f}), {bayW * .5f + .06f, .12f, .10f}, P(lime, M_LIMESTONE));
                        for (int m0 = -1; m0 <= 1; m0++)
                            bm.box(M4::translate({sx + m0 * bayW * .24f, 1.72f, zf + .11f}), {.028f, .92f, .035f}, P(cedar, M_BENCHWOOD));
                        bm.roundBox(M4::trs({sx, 2.88f, zf + .46f}, Q::rx(.36f)), {bayW * .52f, .045f, .46f}, .02f, P(awnCol, M_CLOTH), 1);
                        bm.roundBox(M4::trs({sx, 2.95f, zf + .44f}, Q::rx(.36f)), {bayW * .50f, .032f, .42f}, .02f, P(SNOW * .92f, M_SNOW), 1);
                    }
                }

                // Upper stories: recessed multi-pane sash & round-arch windows + wrought-iron Juliet balconies!
                const int nw = std::max(3, int(bw / 2.5f));
                for (int fl = 1; fl < floors; fl++) {
                    float fy = gfH + (fl - 1) * fh + fh * .50f;
                    if (fl == floors - 1)
                        bm.box(M4::translate({0, gfH + (fl - 1) * fh, zf + .07f}), {bw * .5f + .08f, .08f, .12f}, P(lime, M_LIMESTONE));
                    bool topRound = (arch != 1 && fl == floors - 1);
                    for (int wi = 0; wi < nw; wi++) {
                        float wx = -bw * .5f + bw * (wi + .5f) / float(nw);
                        float wBright = br.uni() < .18f ? .18f : (.48f + .34f * br.uni());
                        addArchWindow(bm, wx, fy, zf + .04f, .46f, .74f, cedar, P(lime, M_LIMESTONE), P(lime, M_LIMESTONE),
                                      warmWin * wBright, 2, 3, arch == 1 && fl < floors - 1, rgb(0x243e2e), topRound);
                        // Wrought-iron Juliet balcony on 2nd story and center upper bays
                        if (fl == 1 || (fl == 2 && wi == nw / 2)) {
                            float by = fy - .86f;
                            bm.box(M4::translate({wx, by - .04f, zf + .26f}), {.62f, .05f, .22f}, P(lime, M_LIMESTONE));
                            bm.box(M4::translate({wx, by + .42f, zf + .44f}), {.60f, .022f, .022f}, P(iron, M_METAL));
                            for (int bl = -4; bl <= 4; bl++)
                                bm.cylinder(M4::translate({wx + bl * .13f, by, zf + .44f}), .012f, .012f, .42f, P(iron, M_METAL), 5);
                        }
                    }
                }

                // Heavy corbelled stone cornice + varied Parisian mansard / triangular pediment rooflines!
                bm.box(M4::translate({0, H + .16f, zf + .16f}), {bw * .5f + .20f, .16f, .24f}, P(lime, M_LIMESTONE));
                for (int dc = -int(bw * .7f); dc <= int(bw * .7f); dc++)
                    bm.box(M4::translate({dc * .62f, H - .05f, zf + .14f}), {.065f, .09f, .10f}, P(lime, M_LIMESTONE));

                if (arch == 0 || arch == 2) {
                    // Steep slate mansard roof with snow crest, dormer windows & brick chimneys!
                    const float mH = 2.15f;
                    bm.roundBox(M4::trs({0, H + mH * .5f, .45f}, Q::rx(-.22f)), {bw * .49f, mH * .52f, bd * .44f}, .06f, P(slate, M_ROOF), 2);
                    bm.roundBox(M4::translate({0, H + mH + .08f, .15f}), {bw * .47f, .10f, bd * .40f}, .06f, P(SNOW, M_SNOW), 2);
                    int nDorm = std::max(2, nw / 2);
                    for (int dm = 0; dm < nDorm; dm++) {
                        float dx = -bw * .34f + (nDorm > 1 ? (bw * .68f) * dm / float(nDorm - 1) : 0.f);
                        bm.box(M4::translate({dx, H + 1.02f, zf - .42f}), {.48f, .62f, .48f}, P(lime, M_LIMESTONE));
                        addTriPediment(bm, dx, H + 1.64f, zf - .42f, .54f, .38f, .92f, P(lime, M_LIMESTONE), P(slate, M_ROOF), true);
                        bm.box(M4::translate({dx, H + .98f, zf + .07f}), {.32f, .46f, .02f}, P(warmWin * .58f, M_WINDOW));
                    }
                } else {
                    // Classical parapet balustrade & central triangular limestone pediment!
                    bm.box(M4::translate({0, H + .58f, zf - .06f}), {bw * .5f, .32f, .18f}, P(wallCol, wallMat));
                    bm.box(M4::translate({0, H + .92f, zf - .04f}), {bw * .5f + .08f, .08f, .24f}, P(lime, M_LIMESTONE));
                    addTriPediment(bm, 0.f, H + .92f, zf - .04f, std::min(2.6f, bw * .28f), 1.25f, .28f, P(lime, M_LIMESTONE), P(lime, M_LIMESTONE), true);
                    bm.roundBox(M4::translate({0, H + 1.02f, 0}), {bw * .5f, .08f, bd * .48f}, .05f, P(SNOW, M_SNOW), 2);
                }
                for (int ch = -1; ch <= 1; ch += 2) {
                    bm.box(M4::translate({ch * (bw * .36f), H + 2.1f, -1.2f}), {.34f, 1.1f, .34f}, P(rgb(0x6e3428), M_BRICK));
                    bm.box(M4::translate({ch * (bw * .36f), H + 3.24f, -1.2f}), {.40f, .08f, .40f}, P(SNOW, M_SNOW));
                }
                // Warm architectural cornice & shopfront holiday bulb outlines
                bm.append(stringLights(s, {{-bw * .5f, H + .22f, zf + .32f}, {bw * .5f, H + .22f, zf + .32f}}, int(bw * 3.2f), bseed + 50u, nullptr, .05f, true), M4{});
                bm.append(stringLights(s, {{-bw * .5f, gfH + .12f, zf + .22f}, {bw * .5f, gfH + .12f, zf + .22f}}, int(bw * 3.2f), bseed + 90u, nullptr, .08f, true), M4{});
                bm.computeBounds();
                k.add(bm, t);
                out->highLights.push_back({{bx, 2.4f, bz + zf + 2.2f}, V3{1.55f, .98f, .46f} * 1.35f, 14.f, .04f});
            }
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
        auto H = k.flat([hy, hz](float x, float z) {
            float dx = (x + .1f) / 5.2f, dz = (z + 7.6f) / 2.6f; float r = std::sqrt(dx * dx + dz * dz);
            float h = r < 1 ? -.15f : .3f * smoothstep(1, 1.7f, r) + rolling(x, z, 30, .35f);   // the pond bed lies under the ice (y = 0)
            return h + (hy - .3f) * smoothstep(30, -hz - 8, -z);
        });
        k.terrain(H);
        water.grid(-6, -11, 6, -4.4f, 60, 34, [](float, float) { return 0.f; }, [](float x, float, float z, V3) {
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
        e.backdrop = {13, 0, -195, .625f, .48f, {.74f, .82f, 1.04f}, 0, .65f};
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
            k.stat.grid(-80, -20, 80, 3, 120, 46, k.flat([&](float x, float z) {
                float edge = shore(x); float d = z - edge;
                return d > 0 ? .4f + .35f * fbm2(x * .2f, z * .2f, 4, 20) + d * .03f : -.3f;
            }), [&](float, float, float, V3 n) { return n.y < .7f ? Paint{rgb(0x5a5652), M_ROCK} : Paint{SNOW, M_SNOW}; });
            Rng r(20);
            for (int n = 0; n < 34; n++) {
                float x = r.range(-40, 40), z = shore(x) + r.range(-.5f, 6.f);
                k.add(rock(s, 2000u + uint32_t(n), V3{r.range(.5f, 1.6f), r.range(.35f, 1.f), r.range(.5f, 1.4f)}, .5f), M4::trs({x, .1f, z}, Q::ry(r.range(0, 6))));
            }
            water.grid(-140, -400, 140, -5, 110, 110, [](float, float) { return 0.f; }, [](float x, float, float z, V3) {
                float n = fbm2(x * .05f, z * .05f, 3, 4);
                // Entire lake surface is continuous glossy reflective ice (zero matte M_SNOW blocks!) so skaters reflect everywhere.
                return Paint{mix(rgb(0x7ea2bc), rgb(0x98bad0), smoothstep(-.35f, .45f, n)), M_ICE};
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
            k.terrainHeight = H;
            k.stat.grid(-160, -260, 120, 3, 280, 200, H, [](float, float y, float, V3 n) {
                if (y < -.1f) return Paint{rgb(0x2a2c30), M_ROCK};
                return n.y < .6f ? Paint{rgb(0x4a4642), M_ROCK} : Paint{SNOW, M_SNOW};
            });
            // Rear blue-hour horizon backlight so Lake Superior's ripples shimmer clearly behind the shore elves!
            e.sky.horizon = {.18f, .30f, .54f}; e.sky.groundHaze = {.15f, .26f, .48f};
            e.sky.sunDir = normalize({.15f, .05f, -1.f}); e.sky.sunColor = {.62f, .82f, 1.25f}; e.sky.sunGlow = .42f;
            water.grid(-1600, -3000, 1600, 3, 80, 120, [](float, float) { return -.3f; }, [](float, float, float, V3) { return Paint{rgb(0x142c52), M_WATER}; });
            Rng r(20);
            // Shore boulders, snow capped.
            for (int n = 0; n < 40; n++) {
                float z = -r.range(5, 60), x = shoreX(z) + r.range(-1.5f, .8f);
                k.add(rock(s, 2000u + uint32_t(n), V3{r.range(.4f, 1.3f), r.range(.3f, .8f), r.range(.4f, 1.1f)}, .8f, M_ROCK, rgb(0x4a4640)), M4::trs({x, H(x, z) - .2f, z}, Q::ry(r.range(0, 6))));
            }
            // Snow-laden spruces on the point; foreground trees on the left shore wear rich Christmas decorations
            // with blinking/flashing lights (M_BLINKLAMP), mirrored in Lake Superior!
            k.forestSnow = 1.25f; k.forestTint = {.7f, .8f, 1.f};
            // Foreground decorated Christmas trees along the snowy left shoreline (Image 1 foreground trees).
            struct FgTree { float x, z, h; uint32_t seed; };
            const FgTree fgTrees[4] = {
                {-4.5f, -13.5f, 5.2f, 2091u},
                {-2.1f, -16.2f, 4.4f, 2092u},
                {-6.6f, -17.8f, 6.0f, 2093u},
                {-0.6f, -20.8f, 4.9f, 2094u},
            };
            for (const auto& ft : fgTrees) {
                M4 tm = M4::trs({ft.x, H(ft.x, ft.z) - .06f, ft.z}, Q::ry(hash01(ft.seed) * TAU));
                k.add(heroChristmasTree(s, ft.seed, ft.h, &k.lights, &tm, .82f), tm);
            }
            for (int n = 0, tries = 0; n < 70 && tries < 600; tries++) {
                float z = -r.range(18, 60), x = shoreX(z) - r.range(1.5f, 9.f);
                // Keep a clean snowy pocket on the background point (2.6, -24.5) for the elves decorating the tree!
                if (std::hypot(x - 2.6f, z + 24.5f) < 3.6f) continue;
                if (!k.clearView({x, 0, z}, 45, 600, 1e9f)) continue;
                bool lit = shoreX(z) - x < 5.5f && -z < 55;
                k.tree({x, H(x, z), z}, r.range(3.5f, 7), 2020u + uint32_t(n), 1.1f, lit ? 2 : 0, k.forestTint, 1.1f);
                n++;
            }
            k.forest(-160, 60, -250, -30, 260, 9, 20, 201, [&](V3 p) { return shoreX(p.z) - p.x > 8 && k.clearView(p, 60, 250, 2000); }, H);
            // Blinking/flashing coloured string lights over the shrubs along the water's edge.
            for (int n = 0; n < 8; n++) {
                float z0 = -9.f - n * 5.5f, z1 = z0 - 5;
                V3 a{shoreX(z0) - 1.2f, 0, z0}, b{shoreX(z1) - 1.4f, 0, z1}; a.y = H(a.x, a.z) + .7f; b.y = H(b.x, b.z) + .9f;
                k.add(stringLights(s, {a, b}, 26, 2050u + uint32_t(n), &k.lights, .25f, false, true), M4{});
            }
            out->actionCenter = {0, 0, -15};
        }
        // Distant Lake Superior wooded headland (Pictured Rocks) peeking at the horizon across the lake.
        e.backdrop = {12, 0, frozen ? 122.f : -54.f, .625f, .24f, {.48f, .62f, 1.0f}, 0, .40f};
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
        auto H = k.flat([night, hy, hz](float x, float z) {
            float base = rolling(x, z, 29, .3f) + .6f * smoothstep(14, 22, -z) * (.5f + .5f * noise2(x * .1f, 1, 3));
            if (night) return base * (1 - smoothstep(8, 14, -z)) + hy * smoothstep(9, 40, -z) + std::max(0.f, -z - 85) * .35f;  // falls from 9 m so the cabin (row 390) shows over the brow
            return base + (hy - .3f) * smoothstep(38, -hz - 8, -z) + std::max(0.f, -z + hz - 25) * .3f;
        });
        k.terrain(H);
        cabin(k, home, .35f, 7, 6, 293, true, night);
        out->chimneys.push_back(home + V3{-1, 5.6f, -1});
        // Warm-lit trees beside the cabin and a soft glow on the snow.
        const V3 lt[] = {{-7, 0, 2}, {-11, 0, -2}, {-4.5f, 0, 5}, {6.5f, 0, -5}};
        for (int n = 0; n < 4; n++) k.tree(home + lt[n], (n == 3 ? 7.f : 5.5f + n) / spruceTop(s), 2900u + uint32_t(n), .4f, 1, {1, 1, 1}, 1.15f);
        k.lights.push_back({home + V3{-4, 2.5f, 6}, V3{1.6f, .95f, .45f} * 40, 22, .05f});
        k.forestSnow = 1.25f; k.forestTint = night ? V3{.55f, .65f, .9f} : V3{.78f, .88f, 1.05f};
        if (night) {
            k.photoTree(731, 556, 1.28f, 23 / 56.f, 291);
            // The snag's foot in the photograph (449, 589): the nearest spot along that row clear of every walker (the
            // bear calls sweep across the foreground; if they cover the whole row, the snag is left out).
            for (float off : {0.f, 20.f, -20.f, 40.f, -40.f, 60.f, -60.f, 80.f, 100.f, 120.f, 140.f, 160.f, 180.f, 200.f}) {
                V3 at = k.G(449 + off, 589);
                if (k.tread.at(at.x, at.z) > .9f) { k.add(rock(s, 292, {.35f, .3f, .35f}, .8f, M_BARK, rgb(0x5a4030)), M4::translate(at)); break; }
            }
            k.tree(lens.at(60, 0, 18) * V3{1, 0, 1}, 15, 294, 1.1f, 0, k.forestTint, .9f);
            k.tree(lens.at(1200, 0, 20) * V3{1, 0, 1}, 17, 295, 1.1f, 0, k.forestTint, 1.f);
            k.forest(-90, 90, -150, -14, 260, 9, 19, 296, [&](V3 p) {
                return dist2D(p, home) > 14 && k.clearView(p, 75, 200, 1100); }, H);
        } else {
            k.photoTree(court ? 1114.f : 974.f, 488, 1.38f, 23 / 56.f, 295);
            k.photoTree(court ? 202.f : 584.f, 545, 1.56f, 91 / 128.f, 296);
            k.tree(lens.at(20, 0, 16) * V3{1, 0, 1}, 14, 297, 1.15f, 0, k.forestTint, .9f);
            k.tree(lens.at(1220, 0, 18) * V3{1, 0, 1}, 16, 298, 1.15f, 0, k.forestTint, 1.f);
            k.forest(-90, 90, -150, -22, 220, 8, 19, 299, [&](V3 p) { return k.clearView(p, 60, 150, 1130) && dist2D(p, home) > 13; }, H);
            k.add(snowMound(s, 298, {2.2f, .45f, 1.2f}), M4::translate(k.G(150, 392)));  // clear of the visiting elves' stage (370, 407)
            k.add(snowMound(s, 299, {2.5f, .45f, 1.3f}), M4::translate(k.G(680, 377)));
        }
        // Snowy alpine massif (Mount Robson, CC0) behind the clearing; aurora & stars shine above its skyline on plate 2.
        if (night) e.backdrop = {11, 0, -150, .625f, .18f, {.48f, .60f, 1.0f}, 0, .38f};
        else       e.backdrop = {11, 0, -95, .625f, .72f, {.82f, .88f, 1.04f}, 0, .75f};
        out->actionCenter = k.G(660, 490);
        break;
    }
    // ------------------------------------------------------------------ 4 Cathedral Valley (night clearing ringed by golden-lit spruces)
    case 4: {
        envWarmNight(e);
        // A flat snow clearing; a dark forested slope rises behind the lit trees, a canyon wall at the top right.
        auto H4 = k.flat([](float x, float z) {
            float d = -z;
            float slope = std::max(0.f, d - 17) * .62f * (.85f + .15f * noise2(x * .04f, 1, 4));
            float wall = 60 * smoothstep(8, 30, x) * smoothstep(38, 60, d) * (.8f + .2f * fbm2(x * .05f, z * .05f, 3, 41));
            return rolling(x, z, 4, .12f) + slope + wall;
        });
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
        // The Yeti's young firs (unlit: he brings the stars), as slender / full as the original's tree cards.
        k.photoTree(1137, 568, 1.78f, 94 / 289.f, 41);
        k.photoTree(518, 545, 1.50f, 66 / 106.f, 42);
        // Dark forest up the slope and along the edges of the clearing.
        k.forestSnow = .35f; k.forestTint = {.5f, .55f, .5f};
        k.forest(-90, 90, -120, -18, 560, 9, 18, 44, nullptr, H4);
        k.forest(-60, -12, -20, -9, 14, 6, 11, 46, [&](V3 p) { return p.x < -8; }, H4);
        e.backdrop = {13, 0, -120, .625f, .22f, {.52f, .62f, .94f}, 0, .42f};
        for (auto& l : k.lights) l.color = l.color * 2.6f;
        out->actionCenter = k.G(879, 542);
        break;
    }
    // ------------------------------------------------------------------ 11 Mountain Avenue / 25 Lantern Market (downtown Banff Avenue)
    // Authentic downtown Banff Avenue (100-300 blocks looking toward Cascade Mountain): coursed Rundle stone plinths
    // and piers, heavy dark cedar timber framing & knee braces, steep snow-laden alpine chalet cross-gables, historic
    // red-brick & dressed-limestone heritage blocks, recessed warm shopfront display windows with interior gifts/trees,
    // hanging wrought-iron shop signs, and TRUE recessed entry vestibules aligned with choreo.cpp's animated swinging doors!
    case 11: case 25: {
        envWarmNight(e); e.sky.stars = .35f; e.exposure = 1.32f;
        e.sky.horizon = {.02f, .03f, .07f}; e.sky.zenith = {.003f, .006f, .02f};
        V3 vanish = k.G(611, std::max(lens.horizon + 8.f, 405.f));
        float streetZ = vanish.z;
        const bool asphalt = plate == 11;
        k.terrain(k.flat([](float x, float z) { float side = std::fabs(x) > 6.5f ? .15f : 0; return side + .03f * fbm2(x * .3f, z * .3f, 3, 11); }),
                  [vanish, streetZ, asphalt](float x, float, float z, V3) {
                      float cx = vanish.x * (z / streetZ), dx = std::fabs(x - cx);
                      if (asphalt && dx < 5.2f) {
                          float slush = smoothstep(4.2f, 5.2f, dx) + .35f * smoothstep(.2f, .6f, noise2(x * .8f, z * .3f, 12));
                          return Paint{mix(rgb(0x2c2c32), rgb(0xb8bcc8), clamp(slush, 0, 1)), slush > .5f ? M_SNOW : M_PAVING};
                      }
                      if (dx < 6.5f) return Paint{rgb(0xc8ccd6), M_SNOW};
                      return Paint{dx < 9.5f ? rgb(0x88868c) : SNOW, dx < 9.5f ? M_PAVING : M_SNOW};  // cleared Banff stone sidewalk
                  });

        const float crossZ = k.G(640, 591).z;
        const auto shops = banffAvenueLayout(crossZ);
        const bool mn = mini;

        // Build one photorealistic downtown Banff Avenue storefront (local front face at z = +d/2, facing street).
        auto buildBanffStore = [&](const BanffShop& sh, const M4& worldT) -> MeshData {
            MeshData m; Rng r(sh.seed);
            const float w = sh.width, d = 7.4f, gfH = 3.45f, ufH = 2.95f;
            const float H = gfH + ufH * float(sh.floors - 1);
            const float zf = d * .5f;
            const float zMid = sh.zFront - w * .5f;
            const float doorLX = float(sh.side) * (sh.doorZ - zMid);
            const float doorHW = 0.54f, doorH = 2.22f, recD = 0.88f;

            // Authentic Banff Avenue material palette: Rundle charcoal stone, seasoned dark cedar, heritage brick,
            // dressed buff limestone, warm alpine plaster, deep forest green & burgundy canvas awnings!
            const V3 rundle   = rgb(0x646870);
            const V3 cedar    = rgb(0x4a301f);
            const V3 darkWood = rgb(0x301f15);
            const V3 lime     = rgb(0xc8bca6);
            const V3 slateRf  = rgb(0x2c3238);
            const V3 stucco   = (sh.seed & 1u) ? rgb(0xdacbb4) : rgb(0xcabca6);
            const V3 hBrick   = (sh.seed & 2u) ? rgb(0x743125) : rgb(0x622c24);
            const V3 cedarWall= (sh.seed & 1u) ? rgb(0x7a5032) : rgb(0x664228);
            const V3 awningC  = (sh.index % 3 == 0) ? rgb(0x6e2026) : (sh.index % 3 == 1) ? rgb(0x1f4a32) : rgb(0x28384c);
            const V3 warmShop = rgb(0xd88e42);
            const V3 warmRoom = rgb(0xc4803a);

            // 1. Rear solid core of building (behind the 0.88 m front vestibule & recessed display-window zone).
            const float coreD = d - recD;
            const Paint upperWallP = (sh.arch == 1) ? P(hBrick, M_BRICK)
                                   : (sh.arch == 2) ? P(cedarWall, M_BENCHWOOD)
                                                    : P(stucco, M_WORKSHOPWALL);
            m.box(M4::translate({0, H * .5f, -recD * .5f}), {w * .5f, H * .5f, coreD * .5f}, upperWallP);
            // Upper stories (y >= gfH) extend flush to the front facade z = +zf!
            const float upH = H - gfH;
            m.box(M4::translate({0, gfH + upH * .5f, zf - recD * .5f}), {w * .5f, upH * .5f, recD * .5f}, upperWallP);

            // 2. Ground-floor Rundle Stone & heavy cedar timber storefront with TRUE recessed entry doorway!
            //    Left & right flanking wall bays around the doorway opening [doorLX - doorHW, doorLX + doorHW].
            auto addShopFrontBay = [&](float x0, float x1) {
                float bw = x1 - x0;
                if (bw < .25f) return;
                float bx = (x0 + x1) * .5f;
                // Rundle stone lower stallriser wall (y = 0..0.72 m) & transom bulkhead (y = 2.68..gfH).
                m.box(M4::translate({bx, .36f, zf - recD * .5f}), {bw * .5f, .36f, recD * .5f}, P(rundle, M_RUNDLESTONE));
                m.box(M4::translate({bx, .75f, zf + .03f}), {bw * .5f + .02f, .05f, .10f}, P(lime, M_LIMESTONE));
                m.box(M4::translate({bx, 3.06f, zf - recD * .5f}), {bw * .5f, .39f, recD * .5f}, P(darkWood, M_BENCHWOOD));
                // Rundle stone end piers on outer sides of bay.
                if (bw >= 1.4f) {
                    float winW = bw - .46f;
                    // Recessed 0.34 m deep warm boutique display window box!
                    const float zGlass = zf - .34f;
                    // Interior warm lit display back-wall + side reveals + display shelf!
                    m.box(M4::translate({bx, 1.72f, zGlass}), {winW * .5f, .92f, .02f}, P(warmShop * .56f, M_WINDOW));
                    m.box(M4::translate({bx, 2.38f, zGlass + .02f}), {winW * .5f, .24f, .02f}, P(warmShop * .36f, M_WINDOW));
                    m.box(M4::translate({bx, .82f, zf - .18f}), {winW * .5f, .04f, .18f}, P(cedar, M_BENCHWOOD));
                    // 3D interior boutique display silhouettes (warm gift boxes & mini spruce visible inside the window!).
                    m.roundBox(M4::trs({bx - winW * .22f, 1.02f, zf - .19f}, Q::ry(.25f)), {.14f, .14f, .12f}, .015f, P(rgb(0x9e1c22), M_PAINT), 1);
                    m.roundBox(M4::trs({bx - winW * .04f, .98f, zf - .17f}, Q::ry(-.3f)), {.12f, .10f, .11f}, .015f, P(rgb(0x1e5c34), M_PAINT), 1);
                    m.cone(M4::translate({bx + winW * .20f, .86f, zf - .20f}), .22f, .78f, P(rgb(0x1b4c2a), M_NEEDLES), 8);
                    // Crisp dark cedar storefront mullions & transom rail at front plane.
                    const int nBays = std::max(2, int(winW / 1.05f));
                    for (int bi = 0; bi <= nBays; bi++) {
                        float mx = mix(bx - winW * .5f, bx + winW * .5f, bi / float(nBays));
                        m.box(M4::translate({mx, 1.72f, zf - .04f}), {.032f, .94f, .045f}, P(darkWood, M_BENCHWOOD));
                    }
                    m.box(M4::translate({bx, 2.26f, zf - .04f}), {winW * .5f + .02f, .035f, .045f}, P(darkWood, M_BENCHWOOD));
                    m.box(M4::translate({bx, 2.66f, zf - .02f}), {winW * .5f + .04f, .045f, .055f}, P(cedar, M_BENCHWOOD));
                    // Sloped canvas or cedar-timber Banff snow-shed awning over wide display windows!
                    if (sh.arch == 1 || sh.arch == 3) {
                        m.roundBox(M4::trs({bx, 2.86f, zf + .44f}, Q::rx(.38f)), {winW * .52f, .04f, .48f}, .02f, P(awningC, M_CLOTH), 1);
                        m.roundBox(M4::trs({bx, 2.93f, zf + .42f}, Q::rx(.38f)), {winW * .50f, .028f, .44f}, .02f, P(SNOW * .92f, M_SNOW), 1);
                        // Scalloped front valance bar.
                        m.box(M4::translate({bx, 2.65f, zf + .87f}), {winW * .52f, .09f, .016f}, P(awningC, M_CLOTH));
                    } else {
                        // Heavy cedar timber snow-shed canopy with diagonal timber brackets (classic Banff chalet!).
                        m.roundBox(M4::trs({bx, 2.94f, zf + .46f}, Q::rx(.34f)), {winW * .54f, .055f, .52f}, .02f, P(slateRf, M_ROOF), 1);
                        m.roundBox(M4::trs({bx, 3.04f, zf + .44f}, Q::rx(.34f)), {winW * .52f, .045f, .48f}, .028f, P(SNOW, M_SNOW), 2);
                        for (int sd = -1; sd <= 1; sd += 2)
                            m.box(M4::trs({bx + sd * (winW * .42f), 2.66f, zf + .30f}, Q::rx(-.72f)), {.045f, .055f, .34f}, P(cedar, M_BENCHWOOD));
                    }
                    k.lights.push_back({worldT.point({bx, 1.85f, zf + 1.0f}), V3{1.15f, .72f, .34f} * .45f, 5.2f, .05f});
                } else {
                    // Narrow side wall pier in coursed Rundle stone!
                    m.box(M4::translate({bx, gfH * .5f, zf - recD * .5f}), {bw * .5f, gfH * .5f, recD * .5f}, P(rundle, M_RUNDLESTONE));
                }
            };

            if (sh.hasDoor) {
                addShopFrontBay(-w * .5f, doorLX - doorHW);
                addShopFrontBay(doorLX + doorHW, w * .5f);
                // TRUE 0.88 m deep recessed entry vestibule at doorLX! (NO wall blocking y = 0..doorH!)
                // Header beam & warm glowing transom window above the open doorway (y = doorH..gfH).
                m.box(M4::translate({doorLX, 2.84f, zf - recD * .5f}), {doorHW + .06f, .62f, recD * .5f}, P(darkWood, M_BENCHWOOD));
                m.box(M4::translate({doorLX, 2.48f, zf - .16f}), {doorHW - .06f, .20f, .02f}, P(warmShop * .62f, M_WINDOW));
                m.box(M4::translate({doorLX, 2.48f, zf - .12f}), {.02f, .20f, .02f}, P(cedar, M_BENCHWOOD));
                // Heavy Rundle-stone & cedar timber doorway jamb columns framing the entrance!
                for (int sd = -1; sd <= 1; sd += 2) {
                    float jx = doorLX + sd * (doorHW + .14f);
                    m.box(M4::translate({jx, .95f, zf + .02f}), {.16f, .95f, .22f}, P(rundle, M_RUNDLESTONE));
                    m.box(M4::translate({jx, 2.45f, zf + .01f}), {.12f, 1.00f, .18f}, P(cedar, M_BENCHWOOD));
                    // Side vestibule inner walls (dark wood) extending back to zf - recD.
                    m.box(M4::translate({doorLX + sd * (doorHW + .02f), doorH * .5f, zf - recD * .5f}), {.03f, doorH * .5f, recD * .5f}, P(darkWood, M_BENCHWOOD));
                }
                // Warm-lit recessed interior back wall behind vestibule + stone threshold step + overhead entry sconce!
                m.box(M4::translate({doorLX, doorH * .5f, zf - recD + .04f}), {doorHW + .02f, doorH * .5f, .03f}, P(warmShop * .34f, M_WINDOW));
                m.box(M4::translate({doorLX, .04f, zf - recD * .4f}), {doorHW + .06f, .04f, recD * .55f}, P(lime, M_LIMESTONE));
                m.sphere(M4::trs({doorLX, doorH + .05f, zf - .38f}, {}, V3{1, 1, 1} * .07f), P(V3{2.2f, 1.55f, .75f}, M_LAMP), 8, 6);
                // Timber entry portico canopy above door + wrought-iron hanging shop signboard!
                m.roundBox(M4::trs({doorLX, 2.98f, zf + .44f}, Q::rx(.32f)), {doorHW + .34f, .05f, .48f}, .02f, P(slateRf, M_ROOF), 1);
                m.roundBox(M4::trs({doorLX, 3.06f, zf + .42f}, Q::rx(.32f)), {doorHW + .32f, .038f, .44f}, .024f, P(SNOW, M_SNOW), 2);
                // Projecting Banff carved wooden shop sign hung on dark iron scroll bar!
                float signX = doorLX + ((doorLX < 0) ? (doorHW + .28f) : -(doorHW + .28f));
                m.box(M4::translate({signX, 3.16f, zf + .42f}), {.025f, .025f, .44f}, P(rgb(0x1e2022), M_METAL));
                m.roundBox(M4::translate({signX, 2.86f, zf + .56f}), {.032f, .22f, .34f}, .012f, P(cedar, M_BENCHWOOD), 1);
                m.box(M4::translate({signX, 2.86f, zf + .56f}), {.038f, .17f, .29f}, P(awningC, M_PAINT));
                k.lights.push_back({worldT.point({doorLX, 2.35f, zf + .65f}), V3{1.35f, .88f, .42f} * .55f, 4.8f, .04f});
            } else {
                addShopFrontBay(-w * .5f, w * .5f);
            }

            // Heavy Rundle stone corner pilasters framing left & right edges of the building!
            for (int sd = -1; sd <= 1; sd += 2) {
                m.box(M4::translate({sd * (w * .5f - .16f), gfH * .5f, zf + .04f}), {.22f, gfH * .5f, .20f}, P(rundle, M_RUNDLESTONE));
                m.box(M4::translate({sd * (w * .5f - .12f), gfH + upH * .5f, zf + .03f}), {.14f, upH * .5f, .12f},
                      sh.arch == 1 ? P(lime, M_LIMESTONE) : P(cedar, M_BENCHWOOD));
            }
            // Heavy horizontal timber / limestone fascia band separating ground shopfront from upper stories!
            m.box(M4::translate({0, gfH, zf + .07f}), {w * .5f + .06f, .14f, .14f},
                  sh.arch == 1 ? P(lime, M_LIMESTONE) : P(cedar, M_BENCHWOOD));

            // 3. Upper-story Banff architectural detailing (recessed multi-pane windows, half-timbering, balconies!).
            const int nw = std::max(2, int(w / 2.2f));
            for (int fl = 1; fl < sh.floors; fl++) {
                float fy = gfH + (fl - 1) * ufH + ufH * .52f;
                if (fl > 1)
                    m.box(M4::translate({0, gfH + (fl - 1) * ufH, zf + .06f}), {w * .5f + .05f, .09f, .10f},
                          sh.arch == 1 ? P(lime, M_LIMESTONE) : P(cedar, M_BENCHWOOD));
                for (int wi = 0; wi < nw; wi++) {
                    float wx = -w * .5f + w * (wi + .5f) / float(nw);
                    float dim = 0.42f + 0.24f * hash01(sh.seed ^ uint32_t(fl * 13 + wi * 7));
                    bool archWin = (sh.arch == 1 && fl == sh.floors - 1);
                    addArchWindow(m, wx, fy, zf, .44f, .64f,
                                  sh.arch == 1 ? rgb(0x2a2420) : cedar,
                                  sh.arch == 1 ? P(lime, M_LIMESTONE) : P(cedar, M_BENCHWOOD),
                                  sh.arch == 1 ? P(lime, M_LIMESTONE) : P(cedar, M_BENCHWOOD),
                                  warmRoom * dim, 2, 2, (sh.arch == 0 || sh.arch == 2),
                                  (sh.arch == 0) ? rgb(0x263f2e) : rgb(0x522620), archWin);
                }
                // Authentic Banff Swiss-chalet dark cedar half-timbering posts & diagonal knee braces (archetypes 0 & 3)!
                if (sh.arch == 0 || sh.arch == 3) {
                    for (int pi = 1; pi < nw; pi++) {
                        float px = -w * .5f + w * float(pi) / float(nw);
                        m.box(M4::translate({px, gfH + (fl - 1) * ufH + ufH * .5f, zf + .035f}), {.065f, ufH * .5f, .05f}, P(cedar, M_BENCHWOOD));
                    }
                    for (int sd = -1; sd <= 1; sd += 2) {
                        float bx = sd * (w * .5f - .52f);
                        m.box(M4::trs({bx, gfH + (fl - 1) * ufH + ufH * .72f, zf + .04f}, Q::rz(sd * .65f)), {.055f, .55f, .05f}, P(cedar, M_BENCHWOOD));
                    }
                }
            }

            // 4. Roofline & authentic Banff Avenue alpine skyline silhouettes!
            const float rh = 2.35f;
            if (sh.arch == 0 || sh.arch == 3) {
                // Iconic street-facing Swiss-chalet / Banff Clock-Tower cross-gable with overhanging timber eaves & snow!
                addTriPediment(m, 0.f, H, zf - .28f, w * .5f + .26f, rh, .58f, upperWallP, P(cedar, M_BENCHWOOD), true);
                // Timber gable ridge beam, king post, and diagonal collar trusses!
                m.box(M4::translate({0, H + rh * .48f, zf + .06f}), {.075f, rh * .46f, .07f}, P(cedar, M_BENCHWOOD));
                m.box(M4::translate({0, H + rh * .32f, zf + .06f}), {w * .34f, .07f, .07f}, P(cedar, M_BENCHWOOD));
                if (sh.arch == 3) {
                    // Ornamental Banff Heritage Clock Face in the gable peak!
                    m.cylinder(M4::trs({0, H + rh * .56f, zf + .08f}, Q::rx(PI / 2)), .54f, .54f, .09f, P(rgb(0x24282c), M_METAL), 20);
                    m.cylinder(M4::trs({0, H + rh * .56f, zf + .11f}, Q::rx(PI / 2)), .44f, .44f, .06f, P(rgb(0xf4e4c0) * .72f, M_WINDOW), 20);
                    m.box(M4::trs({-.07f, H + rh * .60f, zf + .15f}, Q::rz(.55f)), {.022f, .24f, .015f}, P(rgb(0x1c1c20), M_METAL));
                    m.box(M4::trs({ .09f, H + rh * .62f, zf + .15f}, Q::rz(-.72f)), {.018f, .18f, .015f}, P(rgb(0x1c1c20), M_METAL));
                } else {
                    // Cozy attic chalet dormer window inside the timber gable!
                    addArchWindow(m, 0.f, H + rh * .38f, zf + .01f, .38f, .42f, cedar, P(cedar, M_BENCHWOOD), P(cedar, M_BENCHWOOD), warmRoom * .48f, 2, 2);
                }
                // Main pitched chalet roof behind the front gable.
                m.roundBox(M4::translate({0, H + .30f, -.2f}), {w * .5f + .08f, .32f, d * .48f}, .08f, P(slateRf, M_ROOF), 2);
                m.roundBox(M4::translate({0, H + .66f, -.2f}), {w * .5f + .06f, .14f, d * .46f}, .07f, P(SNOW, M_SNOW), 2);
            } else if (sh.arch == 1) {
                // Historic Banff brick & dressed-limestone parapet with corbelled stone cornice & central raised pediment!
                m.box(M4::translate({0, H + .16f, zf + .10f}), {w * .5f + .12f, .18f, .20f}, P(lime, M_LIMESTONE));
                for (int q = -int(w * .7f); q <= int(w * .7f); q++)
                    m.box(M4::translate({q * .58f, H - .06f, zf + .10f}), {.065f, .11f, .09f}, P(lime, M_LIMESTONE));
                m.box(M4::translate({0, H + .54f, zf - .16f}), {w * .5f, .28f, .22f}, P(hBrick, M_BRICK));
                m.box(M4::translate({0, H + .84f, zf - .12f}), {w * .5f + .06f, .08f, .28f}, P(lime, M_LIMESTONE));
                addTriPediment(m, 0.f, H + .84f, zf - .12f, 1.35f, .72f, .26f, P(lime, M_LIMESTONE), P(lime, M_LIMESTONE), true);
                m.roundBox(M4::translate({0, H + .95f, -.1f}), {w * .5f + .04f, .08f, d * .48f}, .05f, P(SNOW, M_SNOW), 2);
            } else {
                // Rocky Mountain pitched snow-laden chalet eave roof with timber rafters!
                const float pitch = .56f, rH = d * .5f * pitch, over = .55f;
                const float ang = std::atan2(rH, d * .5f), sl = std::sqrt(rH * rH + d * d * .25f) + over;
                for (int sd = -1; sd <= 1; sd += 2) {
                    M4 tr = M4::trs({0, H + rH * .5f - over * std::sin(ang) * .5f, sd * (d * .25f + over * .5f * std::cos(ang))}, Q::rx(sd * ang));
                    m.roundBox(tr, {w * .5f + .22f, .09f, sl * .5f}, .04f, P(slateRf, M_ROOF), 1);
                    M4 ts = M4::trs({0, H + rH * .5f - over * std::sin(ang) * .5f + .15f, sd * (d * .25f + over * .5f * std::cos(ang))}, Q::rx(sd * ang));
                    m.roundBox(ts, {w * .5f + .24f, .12f, sl * .5f + .02f}, .08f, P(SNOW, M_SNOW), 2);
                }
                // Exposed rafter tail brackets under front overhang.
                for (int q = -int(w * .55f); q <= int(w * .55f); q++)
                    m.box(M4::translate({q * .72f, H - .08f, zf + .24f}), {.05f, .09f, .26f}, P(cedar, M_BENCHWOOD));
            }

            // 5. Warm Banff Avenue festive Christmas eave/gable outline lights & evergreen shopfront garland!
            {
                const float zL = zf + .18f, sp = mn ? .22f : .16f, br = mn ? .026f : .019f;
                auto bulbLine = [&](V3 a, V3 b) {
                    int cnt = std::max(2, int(length(b - a) / sp));
                    for (int k = 0; k <= cnt; k++) {
                        V3 col = V3{1.75f, 1.15f, .50f} * r.range(.45f, .56f);
                        m.sphere(M4::trs(mix(a, b, k / float(cnt)) + V3{0, -.025f, 0}, {}, V3{br, br * 1.2f, br}), P(col, M_LAMP), 5, 3);
                    }
                };
                if (sh.arch == 0 || sh.arch == 3) {
                    bulbLine({-w * .5f - .18f, H + .02f, zL + .08f}, {0.f, H + rh + .02f, zL + .08f});
                    bulbLine({0.f, H + rh + .02f, zL + .08f}, {w * .5f + .18f, H + .02f, zL + .08f});
                } else {
                    float eY = (sh.arch == 1) ? H + .82f : H + .04f;
                    bulbLine({-w * .5f, eY, zL + (sh.arch == 2 ? .32f : .04f)}, {w * .5f, eY, zL + (sh.arch == 2 ? .32f : .04f)});
                }
                bulbLine({-w * .5f, gfH + .05f, zL}, {w * .5f, gfH + .05f, zL});
                for (int sd = -1; sd <= 1; sd += 2)
                    bulbLine({sd * (w * .5f + .04f), .45f, zL}, {sd * (w * .5f + .04f), H, zL});
                if ((sh.index & 1) == 0) {
                    std::vector<V3> pts; std::vector<float> rr;
                    for (int gi = 0; gi <= 32; gi++) {
                        float u = gi / 32.f;
                        pts.push_back({mix(-w * .48f, w * .48f, u), gfH - .06f - .20f * std::fabs(std::sin(u * PI * 3.f)), zL + .05f});
                        rr.push_back(.10f);
                    }
                    m.tube(pts, rr, P(rgb(0x1c4828), M_NEEDLES), 6);
                }
                k.lights.push_back({worldT.point({0, gfH + .8f, zf + 1.6f}), V3{1.35f, .86f, .42f} * .45f, w * 1.2f, .05f});
            }
            m.computeBounds();
            return m;
        };

        // Place all Banff Avenue buildings, lampposts, and lit sidewalk spruces (strictly clear of every shop doorway!).
        Rng r(11);
        for (const auto& sh : shops) {
            const float zMid = sh.zFront - sh.width * .5f;
            const float cx = vanish.x * (zMid / streetZ);
            const float x = float(sh.side) * (8.5f + 7.4f * .5f) + cx;
            M4 t = M4::trs({x, 0, zMid}, Q::ry(-float(sh.side) * PI / 2));
            k.add(buildBanffStore(sh, t), t);
        }
        // Sidewalk lampposts & festive lit spruces placed safely between doorways.
        for (int side = -1; side <= 1; side += 2) {
            for (int n = 0; n < 9; n++) {
                float z = -5.5f - n * 9.5f;
                if (std::fabs(z - crossZ) < 2.8f) continue;
                float cx = vanish.x * (z / streetZ);
                M4 lp = M4::translate({side * 6.95f + cx, 0, z});
                k.add(lamppost(s, 3.85f, &k.lights, &lp), lp);
            }
            for (int n = 0; n < 10; n++) {
                float zBase = -8.5f - n * 8.2f;
                float th = r.range(2.2f, 3.1f) / spruceTop(s);
                for (float dz : {0.f, 1.6f, -1.6f, 2.8f}) {
                    float tz = zBase + dz;
                    if (std::fabs(tz - crossZ) < 2.6f) continue;
                    bool nearDoor = false;
                    for (const auto& sh : shops)
                        if (sh.side == side && sh.hasDoor && std::fabs(tz - sh.doorZ) < 2.05f) { nearDoor = true; break; }
                    if (nearDoor) continue;
                    float cx = vanish.x * (tz / streetZ);
                    V3 tp{side * 7.65f + cx, 0, tz};
                    if (k.tread.at(tp.x, tp.z) > .3f * th * 1.05f + .25f) {
                        k.tree(tp, th, 1150u + uint32_t(n * 2 + (side > 0 ? 1 : 0)), .25f, 1, {1, 1, 1}, 1.05f);
                        break;
                    }
                }
            }
        }

        // The mountain closing the avenue vista (Cascade Mountain aesthetic via Mount Rainier winter massif, public domain).
        e.backdrop = {10, 0, plate == 11 ? -175.f : -165.f, .625f, .36f, {.58f, .68f, 1.0f}, 0, .45f};
        if (plate == 25) {
            // Packed-snow market (Candle & Clove): warm lights strung across the street.
            for (int n = 0; n < 5; n++) {
                float z = -10.f - n * 7, cx = vanish.x * (z / streetZ);
                k.add(stringLights(s, {{cx - 8, 4.4f, z}, {cx + 8, 4.4f, z - 1}}, 46, 250u + uint32_t(n), &k.lights, .7f, true, true), M4{});
            }
            // Replace the removed Solstice Mill windmill at ground(488, 456) with a large photorealistic decorated
            // Christmas tree with abundant ornaments, tinsel swags, presents, and sparkling blinking lights!
            V3 tp = k.G(488, 456);
            M4 tm = M4::trs(tp, Q::ry(.35f));
            MeshData base;
            base.roundBox(M4::translate({0, .24f, 0}), {.62f, .24f, .62f}, .04f, P(rgb(0x4a2c1c), M_WOOD), 2);
            base.roundBox(M4::translate({0, .48f, 0}), {.66f, .04f, .66f}, .02f, P(rgb(0x8e1c20), M_PAINT), 1);
            k.add(base, tm);
            M4 treeM = M4::trs(tp + V3{0, .38f, 0}, Q::ry(.35f));
            k.add(heroChristmasTree(s, 2525u, 5.5f, &k.lights, &treeM, .24f), treeM);
            k.add(presentPile(s, 2526u, 1.35f, 14), M4::translate(tp));
            out->chimneys.push_back(k.G(693, 478) + V3{-1.14f, 2.98f, -1.15f});
            e.highReflections = true; e.highWaterLevel = .0f;
            out->highLights.push_back({tp + V3{0, 1.4f, 1.8f}, V3{1.8f, 1.15f, .52f} * 1.4f, 8.5f, .12f});
        } else {
            for (int n = 0; n < 3; n++) {
                float z = -14.f - n * 9, cx = vanish.x * (z / streetZ);
                k.add(stringLights(s, {{cx - 8, 4.8f, z}, {cx + 8, 4.8f, z - 1}}, 46, 110u + uint32_t(n), &k.lights, .6f, true), M4{});
            }
            e.reflections = true; e.waterLevel = .0f;  // wet asphalt mirrors the lights (see the water sheet below)
            water.grid(-13, -160, 9, 3, 44, 160, [](float, float) { return .005f; }, [vanish, streetZ](float x, float, float z, V3) {
                float dx = std::fabs(x - vanish.x * (z / streetZ));
                return dx < 4.3f ? Paint{rgb(0x1e1e24), M_ICE} : Paint{rgb(0xb8bcc8), M_SNOW};
            });
        }
        // High-quality warm boutique storefront window-spill snow pools along both sides of Banff Avenue / Market.
        for (const auto& sh : shops) {
            if (sh.zFront < -48.f || sh.zFront > -8.f) continue;
            float zMid = sh.zFront - sh.width * .5f;
            float cx = vanish.x * (zMid / streetZ);
            V3 spill{cx + float(sh.side) * 7.2f, .85f, zMid};
            out->highLights.push_back({spill, V3{1.75f, 1.08f, .48f} * 1.25f, 6.8f, .04f});
        }
        for (auto& l : k.lights) l.color = l.color * 1.4f;
        out->actionCenter = k.G(611, 520);
        break;
    }
    // ------------------------------------------------------------------ 31 Lantern Village (blue hour, brick cottages)
    case 31: {
        envBlueHour(e); e.sky.horizon = {.3f, .32f, .48f}; e.sky.zenith = {.05f, .08f, .2f}; e.sunColor = V3{.7f, .75f, 1.f} * .6f; e.skyAmb = {.2f, .24f, .4f}; e.exposure = 1.3f; e.bloom = 1.5f;
        k.terrain(k.flat([](float x, float z) { return rolling(x, z, 31, .2f) + .9f * smoothstep(20, 45, -z) * smoothstep(-10, 40, x); }));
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
        e.backdrop = {13, 0, -20, .625f, .42f, {.66f, .74f, 1.0f}, 0, .55f};
        for (auto& l : k.lights) l.color = l.color * 1.4f;
        out->highLights.push_back({homeA + V3{-1.2f, 1.1f, -3.2f}, V3{1.85f, 1.12f, .48f} * 1.35f, 8.5f, .06f});
        out->highLights.push_back({homeB + V3{1.5f, 1.1f, -3.6f}, V3{1.85f, 1.12f, .48f} * 1.35f, 8.5f, .06f});
        out->highLights.push_back({meet + V3{0, .9f, -1.5f}, V3{1.55f, 1.02f, .46f} * .95f, 7.5f, .08f});
        out->actionCenter = k.G(916, 562);
        break;
    }
    // ------------------------------------------------------------------ 22 Glacier Alpenglow (Lake McDonald, the elves' fir)
    // As the photograph: wind-carved snow in front, a narrow band of frozen lake, then the snowy range across
    // the far shore under a deep navy, starlit sky. The elves, their fir, the visiting fire and the Yeti's lane
    // all stay on level snow (y = 0 out to 12 m). The lake ends ~20 m out at a hidden drop, so the range can
    // stand far off with its foot on the far-shore line (row ~312) as in the photograph.
    case 22: {
        envBlueNight(e); e.aurora = true; e.climate = .32f; e.sky.moon = 0;
        // Luminous silvery-blue rear ambient & moonlit backlight from behind across Lake McDonald so the rippling
        // alpine water shimmers clearly behind the tree-decorating elves!
        e.sunDir = normalize({-.28f, .28f, -.92f}); e.sunColor = V3{.86f, 1.04f, 1.42f};
        e.skyAmb = {.12f, .17f, .30f}; e.groundAmb = {.085f, .115f, .20f}; e.rim = {.58f, .76f, 1.18f};
        e.exposure = 1.12f; e.waterGlow = .18f;
        e.sky.zenith = {.008f, .016f, .045f};
        e.sky.horizon = {.115f, .185f, .345f};
        e.sky.groundHaze = {.095f, .155f, .295f};
        e.sky.sunDir = normalize({-.22f, .06f, -1.f}); e.sky.sunColor = {.65f, .88f, 1.32f}; e.sky.sunGlow = .52f;
        e.sky.stars = .85f;
        e.fog = {{.04f, .065f, .13f}, .00008f, 0, 40};
        // Level snow terrace (the action). The shore runs diagonally as the photograph's, kept 1 m or more clear of
        // the Yeti's lane (row 544 +- 9, 6.0-6.5 m), the visiting fire (6.1 m) and the elves round their fir.
        auto shore = [&](float x, float d) { float px = 640 + x * lens.focal / std::max(d, .5f); return mix(7.6f, 11.5f, smoothstep(0, 800, px)) + .25f * noise1(px * .02f, 226); };
        auto H22 = [&](float x, float z) {
            float d = -z, ds = shore(x, d), drift = .07f * fbm2(x * .25f, z * .6f, 3, 22) * smoothstep(ds - 3, ds - .5f, d);
            return .05f * fbm2(x * .2f, z * .2f, 3, 22) + drift - .7f * smoothstep(ds - .3f, ds + 1.2f, d);   // bed well under the lake (-.4)
        };
        k.terrainHeight = H22;
        k.stat.grid(-45, -14, 45, 3, 360, 68, H22, [](float, float, float, V3) { return Paint{SNOW, M_SNOW}; });
        // Open alpine lake water to the far shore (row ~318, 18.8 m): gentle wind-rippled alpine water catching the
        // silvery rear horizon light & aurora!
        water.grid(-60, -18.8f, 60, -7, 130, 52, [](float, float) { return -.4f; }, [](float x, float, float z, V3) {
            return Paint{mix(rgb(0x1c3858), rgb(0x365c84), smoothstep(8.5f, 18.8f, -z) * (.85f + .15f * noise2(x * .4f, z * 1.2f, 228))), M_WATER}; });
        e.reflections = true; e.waterLevel = -.4f;
        // Soft rear moonlit ambient sheen across the far water edge so wavelets sparkle from behind!
        k.lights.push_back({{-9.5f, 2.8f, -17.2f}, V3{.52f, .78f, 1.32f} * 1.45f, 16.f, .02f});
        k.lights.push_back({{ 4.5f, 2.8f, -17.8f}, V3{.52f, .78f, 1.32f} * 1.45f, 16.f, .02f});
        k.stat.grid(-60, -40, 60, -6, 60, 34, [](float, float z) { float d = -z; return -.6f - std::max(0.f, d - 18.9f) * 15; },
                    [](float, float, float, V3) { return Paint{rgb(0x2a3040), M_ROCK}; });
        // The range across the lake: the National Park Service's photograph of Lake McDonald (public domain) as the
        // backdrop, its far shore on the lake's far edge (row 318) and its peaks where the original's are, graded to
        // moonlight; the night sky and the aurora show above its skyline.
        e.backdrop = {1, 0, -14, .6f, .30f, {.68f, .80f, 1.06f}}; e.saturation = .76f;
        const float drop = -300;
        {   // A few village lights along the far shore on the left.
            MeshData town; Rng r(225);
            for (int n = 0; n < 14; n++) {
                float d = r.range(2150, 2300), px = r.range(110, 200);
                town.sphere(M4::trs({(px - 640) * d / lens.focal, drop + r.range(1, 6), -d}, {}, V3{1, 1, 1} * r.range(1.6f, 2.6f)), P(V3{1.7f, 1.05f, .45f} * .5f, M_LAMP), 5, 3);
            }
            k.add(town);
        }
        // The elves' fir (height 2.64 m) and its decorations are drawn with the choreography (glacier.cpp).
        out->actionCenter = {2.11672f, 0, -8.23171f};
        out->shadowFarFocus = {0, 0, -30}; out->shadowFarRadius = 40;
        break;
    }
    // ------------------------------------------------------------------ 24 Evergreen Station
    case 24: {
        envFrostDusk(e); e.sky.horizon = {.85f, .62f, .55f};
        float trackZ = k.G(640, 456).z;
        k.terrain(k.flat([&](float x, float z) { return rolling(x, z, 24, .25f) * smoothstep(1.5f, 4, std::fabs(z - trackZ)); }));
        BuildingOpts d; d.w = 9; d.d = 5; d.h = 3.2f; d.logs = true; d.wall = rgb(0x6a4a2e); d.roof = rgb(0x2a4a3a); d.porch = true; d.seed = 241;
        M4 dt = M4::trs({-.9f, 0, -18.6f - 4.f}, Q::ry(-.52f)); k.add(building(s, d, &k.lights, &dt), dt);
        out->chimneys.push_back(dt.point({2.5f, 3.2f + 1.6f + .7f, -.6f}));
        k.forestSnow = 1.25f; k.forestTint = {.78f, .88f, 1.05f}; k.forest(-80, 80, -90, trackZ - 8, 130, 9, 20, 242, [](V3 p) { return dist2D(p, {-.9f, 0, -22.6f}) > 9; });
        k.forest(-70, 70, trackZ + 4, -8, 10, 5, 9, 243, [&](V3 p) { return std::fabs(p.x) > 14; });
        e.backdrop = {11, -90, -125, .67f, .76f, {.96f, .86f, .88f}, 0, .78f};
        out->highLights.push_back({{-3.2f, 1.4f, -19.2f}, V3{1.85f, 1.15f, .50f} * 1.55f, 9.5f, .05f});
        out->highLights.push_back({{ 1.8f, 1.4f, -19.8f}, V3{1.85f, 1.15f, .50f} * 1.55f, 9.5f, .05f});
        out->actionCenter = {0, 0, trackZ};
        break;
    }
    // ------------------------------------------------------------------ 26 Cutter Lane (golden-lit spruces at dusk)
    case 26: {
        envWarmNight(e);  // dusk: a little more sky light than full night
        e.sky.zenith = {.012f, .022f, .06f}; e.sky.horizon = {.09f, .1f, .18f}; e.sky.groundHaze = {.08f, .09f, .15f};
        e.skyAmb = {.12f, .14f, .25f}; e.groundAmb = {.12f, .12f, .16f}; e.sunColor = V3{.6f, .68f, .95f} * .6f; e.exposure = 1.4f;
        const bool sledHill = (story == int(Story::Sled));
        // For Story::Sled (Item 7.4), build a real downhill sledding slope (sledSlopeY) matching the Skiing Hill!
        // For Story::Cutter, preserve the level snowy carriage road.
        std::function<float(float, float)> H26;
        if (sledHill) {
            H26 = [](float x, float z) {
                float d = -z;
                float hill = sledSlopeY(x, z);
                float back = std::max(0.f, d - 28.f) * .48f * (.85f + .15f * noise2(x * .04f, 2, 26));
                return hill + back;
            };
        } else {
            H26 = k.flat([](float x, float z) {
                float d = -z;
                return rolling(x, z, 26, .12f) + std::max(0.f, d - 30) * .5f * (.85f + .15f * noise2(x * .04f, 2, 26));
            });
        }
        k.terrain(H26, [](float x, float y, float z, V3 n) {
            if (-z > 32) return Paint{SNOW * .7f, M_SNOWSCRUB};
            return snowPaint(x, y, z, n);
        });
        auto litSpruce26 = [&](float px, float py, float topPy, uint32_t seed, float wide) {
            if (!sledHill) { k.litSpruce(px, py, topPy, seed, wide); return; }
            V3 base = k.G(px, py);
            float h = std::max(4.f, (py - topPy) * (-base.z) / lens.focal / spruceTop(s));
            base.y = H26(base.x, base.z) - .15f;
            k.tree(base, h, seed, .3f, 1, {1, 1, 1}, wide);
        };
        litSpruce26(100, 330, 120, 261, 1.6f);
        litSpruce26(295, 330, 140, 262, 1.6f);
        litSpruce26(520, 320, 160, 263, 1.5f);
        litSpruce26(640, 322, 220, 264, 1.4f);
        litSpruce26(770, 312, 180, 265, 1.5f);
        litSpruce26(1145, 365, -10, 266, 1.15f);   // shifted slightly right of CutterSign (1002, 455) so its lettering is unobstructed
        k.forestSnow = .4f; k.forestTint = {.55f, .6f, .55f};
        k.forest(-90, 90, -110, -31, 480, 9, 17, 267, nullptr, H26);
        k.forest(-70, -20, -31, -14, 16, 7, 12, 268, nullptr, H26);
        e.backdrop = {13, 0, -145, .625f, .32f, {.60f, .68f, .96f}, 0, .52f};
        for (auto& l : k.lights) l.color = l.color * 2.4f;
        V3 ac = k.G(640, 494); if (sledHill) ac.y = sledSlopeY(ac.x, ac.z);
        out->actionCenter = ac;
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
        auto H = k.flat([sill, wallZ](float x, float z) {
            float h = rolling(x, z, 28, .15f);
            // Shovelled snowbanks either side of the doorstep.
            float bank = std::exp(-std::pow((x - sill.x + 2.4f) / 1.6f, 2.f)) + std::exp(-std::pow((x - sill.x - 2.6f) / 1.8f, 2.f));
            return h + .55f * bank * smoothstep(wallZ + 3.5f, wallZ + .4f, z) * (.8f + .2f * fbm2(x * 2, z * 2, 2, 281));
        });
        k.terrain(H);
        // Photorealistic saddle-notched timber log cabin: cobblestone foundation plinth, varied hand-hewn logs with
        // recessed cream mortar chinking strips, projecting notched log ends with cut end-grain, overhanging snow-laden
        // porch eaves with exposed rafter tails & translucent hanging icicles, wrought-iron porch lantern, evergreen
        // door-lintel garland with blinking fairy bulbs, and architectural paneled red entry door with frosted glazing.
        MeshData wall;
        float L = 9 + wallLeft, x0 = sill.x - wallLeft;
        // Mortared cobblestone foundation plinth beneath the lowest log course.
        wall.roundBox(M4::translate({x0 + L * .5f - .06f, .09f, wallZ}), {L * .5f + .16f, .10f, .20f}, .03f, P(rgb(0x5c5852), M_STONE), 2);
        wall.roundBox(M4::translate({x0 + .02f, .09f, wallZ - 2.9f}), {.20f, .10f, 3.1f}, .03f, P(rgb(0x56524c), M_STONE), 2);
        for (int row = 0; row < 14; row++) {
            float y = .22f + row * .265f;
            float rLog = .138f + .012f * hashRange(uint32_t(row * 13 + 7), -1.f, 1.f);
            V3 c = mix(rgb(0x5e3e26), rgb(0x7a5436), hash01(uint32_t(row * 29 + 3)));
            V3 endGrain = rgb(0xa88258) * hashRange(uint32_t(row + 50), .88f, 1.08f);
            // Front wall log + cut timber end-grain cap projecting past the saddle-notched corner.
            wall.cylinder(M4::trs({x0 - .34f, y, wallZ}, Q::rz(-PI / 2)), rLog, rLog * .98f, L + .34f, P(c, M_WOOD), 16);
            wall.cylinder(M4::trs({x0 - .345f, y, wallZ}, Q::rz(-PI / 2)), rLog * .88f, rLog * .88f, .012f, P(endGrain, M_WOOD), 14);
            // Recessed mortar chinking strip nestled between log courses — split cleanly left & right of the doorway!
            if (row > 0) {
                float doorL = sill.x - 1.06f, doorR = sill.x + 1.06f;
                float xLeft0 = x0 - .02f, xRight1 = x0 + L;
                if (doorL > xLeft0 + .05f) {
                    float wL = (doorL - xLeft0) * .5f;
                    wall.box(M4::translate({xLeft0 + wL, y - .132f, wallZ + .02f}), {wL, .024f, .105f}, P(rgb(0xc4bbb0), M_PLASTER));
                }
                if (xRight1 > doorR + .05f) {
                    float wR = (xRight1 - doorR) * .5f;
                    wall.box(M4::translate({doorR + wR, y - .132f, wallZ + .02f}), {wR, .024f, .105f}, P(rgb(0xc4bbb0), M_PLASTER));
                }
                if (y > 2.38f) {
                    // Above the door lintel, chinking runs continuously across the upper cabin wall.
                    wall.box(M4::translate({sill.x, y - .132f, wallZ + .02f}), {1.06f, .024f, .105f}, P(rgb(0xc4bbb0), M_PLASTER));
                }
                wall.box(M4::translate({x0 + .02f, y, wallZ - 2.95f}), {.105f, .024f, 2.95f}, P(rgb(0xc0b7ac), M_PLASTER));
            }
            // Interlocking side-wall saddle-notched log projecting slightly forward at the corner.
            wall.cylinder(M4::trs({x0 + .02f, y + .132f, wallZ + .34f}, Q::rx(-PI / 2)), rLog, rLog * .98f, 6.2f, P(c * .92f, M_WOOD), 14);
            wall.cylinder(M4::trs({x0 + .02f, y + .132f, wallZ + .345f}, Q::rx(-PI / 2)), rLog * .88f, rLog * .88f, .012f, P(endGrain * .92f, M_WOOD), 12);
        }
        // Overhanging snow-blanketed porch roof eaves, fascia board, exposed wood rafter tails & hanging icicles!
        const float eaveY = 2.86f;
        wall.roundBox(M4::trs({x0 + L * .5f - .25f, eaveY + .28f, wallZ + .38f}, Q::rx(.24f)), {L * .5f + .55f, .08f, .95f}, .03f, P(rgb(0x4a3222), M_WOOD), 2);
        wall.roundBox(M4::trs({x0 + L * .5f - .25f, eaveY + .42f, wallZ + .40f}, Q::rx(.24f)), {L * .5f + .58f, .11f, .98f}, .08f, P(SNOW, M_SNOW), 2);
        for (int rf = 0; rf < 11; rf++) {
            float rx = x0 - .45f + rf * .95f;
            wall.roundBox(M4::trs({rx, eaveY + .16f, wallZ + .55f}, Q::rx(.24f)), {.048f, .07f, .78f}, .012f, P(rgb(0x523622), M_WOOD), 1);
        }
        // Translucent ice icicles hanging naturally along the snowy porch eaves!
        Rng icR(2828);
        for (int ic = 0; ic < 32; ic++) {
            float ix = x0 - .55f + ic * .30f + icR.range(-.06f, .06f);
            float ilen = icR.range(.14f, .38f);
            wall.cone(M4::trs({ix, eaveY + .08f, wallZ + 1.24f}, Q::rx(PI)), .016f + ilen * .02f, ilen, P(rgb(0xd4e8f8), M_ICE), 7);
        }
        k.add(wall);
        // Architectural paneled red entry door with deep timber jamb, sidelights, bevelled muntins, brass hardware & threshold.
        MeshData door; V3 dc{sill.x, 0, wallZ + .12f};
        const V3 red = rgb(0x8e1918), darkRed = rgb(0x6c1212), jambCol = rgb(0x4a301e), brass = rgb(0xdcb444);
        // Heavy outer timber jamb & lintel beam.
        for (int sd = -1; sd <= 1; sd += 2)
            door.roundBox(M4::translate(dc + V3{sd * 1.03f, 1.15f, .02f}), {.075f, 1.16f, .12f}, .015f, P(jambCol, M_WOOD), 2);
        door.roundBox(M4::translate(dc + V3{0, 2.32f, .04f}), {1.16f, .10f, .14f}, .018f, P(jambCol, M_WOOD), 2);
        // Main door slab + raised lower wooden panels + warm frosted recessed glazing + bevelled muntin grid.
        door.roundBox(M4::translate(dc + V3{0, 1.10f, -.02f}), {.48f, 1.08f, .055f}, .012f, P(red, M_PAINT), 2);
        // Raised lower door panels (two recessed/framed wood panels below the glass).
        for (int sd = -1; sd <= 1; sd += 2) {
            door.roundBox(M4::translate(dc + V3{sd * .20f, .46f, .04f}), {.15f, .28f, .016f}, .01f, P(darkRed, M_PAINT), 1);
            door.roundBox(M4::translate(dc + V3{sd * .20f, .46f, .05f}), {.11f, .23f, .014f}, .008f, P(red * 1.08f, M_PAINT), 1);
        }
        // Brass kickplate at door foot.
        door.box(M4::translate(dc + V3{0, .095f, .04f}), {.44f, .075f, .008f}, P(brass * .85f, M_GOLD));
        // Warm glowing glazed window opening + crisp bevelled muntin bars.
        door.box(M4::translate(dc + V3{0, 1.46f, .035f}), {.37f, .56f, .012f}, P(rgb(0xffc97e), M_WINDOW));
        for (int a = 0; a < 4; a++)
            door.box(M4::translate(dc + V3{-.37f + a * .246f, 1.46f, .048f}), {.014f, .57f, .014f}, P(darkRed, M_PAINT));
        for (int b = 0; b < 5; b++)
            door.box(M4::translate(dc + V3{0, .90f + b * .28f, .048f}), {.38f, .014f, .014f}, P(darkRed, M_PAINT));
        // Sidelights with timber frames and frosted panes.
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 sc = dc + V3{sd * .73f, 0, -.01f};
            door.roundBox(M4::translate(sc + V3{0, 1.10f, 0}), {.22f, 1.10f, .05f}, .01f, P(darkRed, M_PAINT), 1);
            for (int b = 0; b < 3; b++) {
                door.box(M4::translate(sc + V3{0, .72f + b * .48f, .042f}), {.135f, .195f, .012f}, P(rgb(0xffc576), M_WINDOW));
                door.box(M4::translate(sc + V3{0, .72f + b * .48f, .052f}), {.145f, .012f, .010f}, P(darkRed, M_PAINT));
            }
            door.box(M4::translate(sc + V3{sd * .23f, 1.12f, .03f}), {.045f, 1.14f, .08f}, P(jambCol, M_WOOD));
        }
        // Rustic stone-and-timber doorstep threshold + snow corners.
        door.roundBox(M4::translate(dc + V3{0, .035f, .18f}), {1.14f, .045f, .26f}, .015f, P(rgb(0x645e56), M_STONE), 2);
        door.sphere(M4::trs(dc + V3{-.96f, .07f, .24f}, {}, {.24f, .07f, .16f}), P(SNOW, M_SNOW), 10, 6);
        door.sphere(M4::trs(dc + V3{ .96f, .07f, .24f}, {}, {.26f, .08f, .17f}), P(SNOW, M_SNOW), 10, 6);
        // Brass escutcheon plate & thumb-latch handle.
        door.roundBox(M4::translate(dc + V3{.38f, .96f, .05f}), {.024f, .095f, .008f}, .006f, P(brass, M_GOLD), 1);
        door.sphere(M4::trs(dc + V3{.38f, 1.00f, .085f}, {}, V3{1, 1, 1} * .030f), P(brass, M_GOLD), 10, 6);
        // Wrought-iron porch wall sconce lantern mounted to the left of the door!
        V3 sconceP = dc + V3{-1.22f, 1.72f, .14f};
        door.box(M4::translate(sconceP + V3{0, 0, -.08f}), {.055f, .11f, .02f}, P(rgb(0x1b1c1e), M_METAL));
        door.tube({sconceP + V3{0, .02f, -.07f}, sconceP + V3{0, .04f, .06f}, sconceP + V3{0, -.02f, .08f}}, {.014f, .012f, .012f}, P(rgb(0x1b1c1e), M_METAL), 6);
        door.append(lantern(s), M4::trs(sconceP + V3{0, -.30f, .08f}, {}, V3{1, 1, 1} * .82f));
        k.add(door);
        // Lush snow-dusted evergreen lintel garland with tiny red berries & blinking warm fairy lights over the doorway!
        {
            MeshData gar;
            std::vector<V3> gp;
            for (int q = 0; q <= 20; q++) {
                float u = q / 20.f;
                float gx = mix(-1.14f, 1.14f, u);
                float sag = .08f * std::sin(PI * std::fmod(u * 2.f, 1.f));
                gp.push_back(dc + V3{gx, 2.38f - sag, .16f});
            }
            gar.tube(gp, std::vector<float>(gp.size(), .078f), P(rgb(0x1b4628), M_NEEDLES), 8);
            for (size_t q = 1; q + 1 < gp.size(); q++) {
                gar.sphere(M4::trs(gp[q] + V3{0, .05f, .03f}, {}, {.06f, .035f, .045f}), P(SNOW, M_SNOW), 6, 4);
                V3 lc = (q & 1) ? V3{1.8f, 1.25f, .55f} : V3{1.7f, .25f, .18f};
                gar.sphere(M4::trs(gp[q] + V3{0, -.02f, .078f}, {}, V3{1, 1, 1} * .018f), P(lc * .62f, M_BLINKLAMP), 6, 4);
            }
            k.add(gar);
        }
        // Warm light from the glazing & practical porch lantern spills realistically onto the logs and snow.
        k.lights.push_back({sconceP + V3{0, -.12f, .18f}, V3{1.8f, 1.05f, .45f} * 2.0f, 8.f, .14f});
        k.lights.push_back({dc + V3{0, .9f, 1.6f}, V3{1.6f, .9f, .45f} * 2.0f, 9, .05f});
        k.lights.push_back({dc + V3{-1.6f, .6f, 1.2f}, V3{1.4f, .8f, .4f} * 1.1f, 7, .05f});
        V3 planter = k.G(plate == 10 ? 150.f : 120.f, plate == 10 ? 470.f : 560.f);
        MeshData pl;
        // Slatted rustic cedar planter box with snow rim, frosted evergreens & red winterberries.
        pl.roundBox(M4::translate(planter + V3{0, .20f, 0}), {.32f, .20f, .24f}, .025f, P(rgb(0x6e4428), M_WOOD), 2);
        pl.roundBox(M4::translate(planter + V3{0, .39f, 0}), {.35f, .035f, .27f}, .018f, P(rgb(0x52321c), M_WOOD), 2);
        pl.append(shrub(s, 281, .30f, .75f), M4::translate(planter + V3{0, .40f, 0}));
        for (int b = 0; b < 10; b++) {
            float a = TAU * b / 10.f;
            pl.sphere(M4::trs(planter + V3{std::cos(a) * .20f, .52f + .06f * (b & 1), std::sin(a) * .16f}, {}, V3{1, 1, 1} * .018f), P(rgb(0xc81c24), M_GLOSSY), 6, 4);
        }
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
        e.backdrop = {13, 0, plate == 10 ? -205.f : -242.f, .625f, .52f, {.74f, .80f, 1.0f}, 0, .65f};
        out->highLights.push_back({dc + V3{1.4f, .65f, 1.4f}, V3{1.7f, 1.0f, .44f} * 1.3f, 7.5f, .06f});
        out->highLights.push_back({planter + V3{0, .85f, .6f}, V3{1.35f, .85f, .42f} * .85f, 5.5f, .04f});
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
        // Beyond the end of Main Street, as in the real town, the Mississippi and the bluffs across it: a hybrid of the
        // USFWS photograph from the Trempealeau refuge with the Minnesota bluffs (Great River Bluffs: Queen's and
        // King's Bluffs) made about three times taller, graded to moonlight (tools/make_backdrops.py trempealeau()).
        e.backdrop = {5, 0, -40, .64f, .5f, {.55f, .65f, .95f}, 0, .4f};
        const float street = -4.5f;
        // The town ends ~90 m out: past it the ground falls away and the frozen river (the photograph) shows.
        k.terrain([street](float x, float z) {
            float r = std::sqrt(x * x + z * z);
            return street + .03f * fbm2(x * .3f, z * .3f, 3, 21) - 60 * smoothstep(90, 110, r);
        },
                  [](float x, float, float z, V3) { return noise2(x * .4f, z * .4f, 22) > .45f ? Paint{SNOW * .75f, M_SNOW} : Paint{rgb(0x2a2a30), M_PAVING}; });
        const V3 C{-.08f, 0, -8}, u{.6f, 0, -.8f}, nrm{.8f, 0, .6f};
        const float yaw = std::atan2(nrm.x, nrm.z);
        auto placeMesh = [&](const MeshData& m, V3 frontLeft, float w, float d) {
            V3 c = frontLeft + u * (w * .5f) - nrm * (d * .5f); c.y = street;
            k.add(m, M4::trs(c, Q::ry(yaw)));
        };
        auto place = [&](BuildingOpts& o, V3 frontLeft) {
            V3 c = frontLeft + u * (o.w * .5f) - nrm * (o.d * .5f); c.y = street;
            M4 t = M4::trs(c, Q::ry(yaw)); k.add(building(s, o, &k.lights, &t), t);
        };
        const V3 warmGlass = rgb(0xc2803c), warmDim = rgb(0x8a5828);

        // 1. Foreground left: the 1888 Hankey Building — aged kiln-fired Upper Mississippi brick, dressed buff
        //    cut-limestone ashlar masonry (M_LIMESTONE: rusticated plinth, crisp stringcourses, smooth angled stone
        //    pediment with capstone, radial limestone voussoirs around the recessed arched upper window), multi-pane
        //    recessed sash windows, and a 24-segment standing-seam oxidized copper Victorian corner turret!
        {
            const float w = 11.6f, d = 10.f, H = 6.2f, zf = d * .5f;
            const V3 brick = rgb(0x6c2b21), stone = rgb(0xc8bca4), trim = rgb(0xc8beaa), darkTr = rgb(0x282624),
                     turRoof = rgb(0x2e3b38), copperSeam = rgb(0x465852), slate = rgb(0x262628);
            MeshData m;
            // Main weathered red-brick body & dressed cut-limestone cornice with corbel dentils & snow cap.
            m.box(M4::translate({0, H * .5f, 0}), {w * .5f, H * .5f, d * .5f}, P(brick, M_BRICK));
            // Subtle vertical brick pilasters dividing the facade into historic structural bays.
            for (float px : {-5.65f, -2.30f, 0.30f, 5.65f})
                m.box(M4::translate({px, H * .5f, zf + .035f}), {.16f, H * .5f, .055f}, P(brick * .92f, M_BRICK));
            // Layered dressed limestone cornice + stone dentil blocks + crisp snow shelf.
            m.box(M4::translate({0, H + .14f, 0}), {w * .5f + .10f, .14f, d * .5f + .10f}, P(stone, M_LIMESTONE));
            m.box(M4::translate({0, H - .06f, zf + .08f}), {w * .5f + .08f, .07f, .12f}, P(stone, M_LIMESTONE));
            for (int q = -10; q <= 10; q++)
                m.box(M4::translate({q * .54f, H - .17f, zf + .07f}), {.055f, .075f, .07f}, P(stone, M_LIMESTONE));
            m.roundBox(M4::translate({0, H + .32f, 0}), {w * .5f + .05f, .07f, d * .5f + .05f}, .045f, P(SNOW, M_SNOW), 2);
            // Dressed limestone plinth & clean horizontal stone belt courses.
            m.box(M4::translate({0, .42f, zf + .03f}), {w * .5f + .04f, .42f, .06f}, P(stone, M_LIMESTONE));
            for (float sy : {3.38f, 3.84f}) {
                m.box(M4::translate({0, sy, zf + .055f}), {w * .5f + .07f, .085f, .085f}, P(stone, M_LIMESTONE));
                m.box(M4::translate({w * .5f + .045f, sy, 0}), {.075f, .085f, d * .5f + .07f}, P(stone, M_LIMESTONE));
            }
            // Ground floor: three recessed mullioned storefront bays with wooden stallrisers & dressed limestone piers.
            const float bayX[3] = {-3.6f, -1.0f, 1.6f};
            for (int i = 0; i < 3; i++) {
                float bx = bayX[i];
                // Recessed wooden storefront surround + warm muted amber interior display glow.
                m.box(M4::translate({bx, 1.85f, zf + .02f}), {1.12f, 1.38f, .05f}, P(darkTr, M_BENCHWOOD));
                m.box(M4::translate({bx, 1.72f, zf + .045f}), {.96f, .96f, .016f}, P(warmGlass * (i == 1 ? .56f : .44f), M_WINDOW));
                m.box(M4::translate({bx, 2.90f, zf + .045f}), {.96f, .20f, .016f}, P(warmDim * .48f, M_WINDOW));
                m.box(M4::translate({bx, 2.70f, zf + .07f}), {1.06f, .05f, .04f}, P(darkTr, M_BENCHWOOD));
                for (float mx : {-.48f, 0.f, .48f})
                    m.box(M4::translate({bx + mx, 1.72f, zf + .065f}), {.032f, .98f, .03f}, P(darkTr, M_BENCHWOOD));
                // Dressed limestone pier base & capital framing each bay.
                m.box(M4::translate({bx - 1.24f, 1.68f, zf + .06f}), {.16f, 1.68f, .08f}, P(brick, M_BRICK));
                m.box(M4::translate({bx - 1.24f, .68f, zf + .09f}), {.20f, .68f, .09f}, P(stone, M_LIMESTONE));
                m.box(M4::translate({bx - 1.24f, 3.22f, zf + .10f}), {.22f, .16f, .11f}, P(stone, M_LIMESTONE));
            }
            // Recessed paneled timber corner entrance at right end of facade.
            m.box(M4::translate({4.45f, 1.68f, zf + .02f}), {.82f, 1.64f, .06f}, P(darkTr, M_BENCHWOOD));
            m.box(M4::translate({4.45f, 1.32f, zf + .045f}), {.60f, 1.04f, .02f}, P(rgb(0x5a341c), M_BENCHWOOD));
            m.box(M4::translate({4.45f, 2.82f, zf + .045f}), {.62f, .28f, .02f}, P(warmGlass * .50f, M_WINDOW));
            // Upper-story signature round-arched centre window with radial cut-limestone voussoirs & SMOOTH stone pediment!
            {
                float cx = 2.65f, wy = 4.62f;
                addArchWindow(m, cx, wy, zf, .52f, .58f, darkTr, P(stone, M_LIMESTONE), P(stone, M_LIMESTONE),
                              warmGlass * .52f, 2, 2, false, {}, true);
                // Smooth sculpted limestone pediment block & triangular raking coping (ZERO jagged stair-steps!).
                m.box(M4::translate({cx, H + .32f, zf + .06f}), {1.12f, .24f, .18f}, P(stone, M_LIMESTONE));
                addTriPediment(m, cx, H + .54f, zf + .06f, 1.18f, .78f, .18f, P(stone, M_LIMESTONE), P(stone * 1.06f, M_LIMESTONE), true);
                // Carved stone finial capstone at apex.
                m.sphere(M4::trs({cx, H + 1.40f, zf + .08f}, {}, V3{1, 1.15f, 1} * .11f), P(stone, M_LIMESTONE), 10, 8);
            }
            // Tall recessed double-hung 2-over-2 sash upper windows with dressed limestone sills & keystoned lintels!
            for (float ux : {-4.1f, -3.1f, -1.0f, 1.25f, 3.92f}) {
                float dim = (ux > 0) ? .48f : .40f;
                addArchWindow(m, ux, 4.78f, zf, .31f, .62f, darkTr, P(stone, M_LIMESTONE), P(stone, M_LIMESTONE),
                              warmGlass * dim, 2, 2, false, {}, false);
            }
            // Side wall (facing Main Street corner): recessed windows with cut-limestone sills & arches.
            for (int i = 0; i < 4; i++) {
                float sz = 2.6f - i * 1.9f;
                m.box(M4::translate({w * .5f + .04f, 1.95f, sz}), {.04f, .54f, .30f}, P(warmDim * .46f, M_WINDOW));
                m.box(M4::translate({w * .5f + .06f, 2.54f, sz}), {.06f, .07f, .36f}, P(stone, M_LIMESTONE));
                m.box(M4::translate({w * .5f + .04f, 4.78f, sz}), {.04f, .68f, .32f}, P(warmGlass * (i < 2 ? .52f : .34f), M_WINDOW));
                m.box(M4::translate({w * .5f + .06f, 4.78f, sz}), {.05f, .025f, .32f}, P(darkTr, M_BENCHWOOD));
                m.box(M4::translate({w * .5f + .06f, 4.06f, sz}), {.07f, .06f, .38f}, P(stone, M_LIMESTONE));
                m.box(M4::translate({w * .5f + .06f, 5.50f, sz}), {.07f, .07f, .38f}, P(stone, M_LIMESTONE));
            }
            // Signature Victorian corner turret: 24-segment dressed limestone corbel, recessed mullioned curved bay
            // windows, standing-seam dark oxidized copper/slate conical roof with 8 raised seam ribs & copper finial!
            {
                V3 tc{w * .5f - .10f, 0, zf - .28f};
                m.cylinder(M4::translate(tc + V3{0, 3.86f, 0}), .44f, .86f, .48f, P(stone, M_LIMESTONE), 24);
                m.cylinder(M4::translate(tc + V3{0, 4.34f, 0}), .83f, .83f, 1.94f, P(darkTr, M_BENCHWOOD), 24);
                // Recessed bay glass (warm muted tungsten glow + darker upper shade) framed by crisp wood mullions.
                m.cylinder(M4::translate(tc + V3{0, 4.64f, 0}), .845f, .845f, .82f, P(warmGlass * .52f, M_WINDOW), 24, false);
                m.cylinder(M4::translate(tc + V3{0, 5.46f, 0}), .845f, .845f, .24f, P(warmDim * .38f, M_WINDOW), 24, false);
                // Horizontal transom rail + lower paneled spandrel molding.
                m.cylinder(M4::translate(tc + V3{0, 5.12f, 0}), .875f, .875f, .048f, P(darkTr, M_BENCHWOOD), 24);
                m.cylinder(M4::translate(tc + V3{0, 4.34f, 0}), .87f, .87f, .30f, P(stone, M_LIMESTONE), 24);
                for (int q = 0; q < 8; q++) {
                    float a = q * PI / 4.f;
                    m.box(M4::trs(tc + V3{std::cos(a) * .86f, 5.32f, std::sin(a) * .86f}, Q::ry(-a)), {.072f, 1.00f, .072f}, P(trim, M_BENCHWOOD));
                }
                // Molded limestone cornice & scalloped eave brackets below turret spire.
                m.cylinder(M4::translate(tc + V3{0, 5.72f, 0}), .90f, .90f, .12f, P(stone, M_LIMESTONE), 24);
                m.cylinder(M4::translate(tc + V3{0, 6.24f, 0}), .96f, 1.02f, .20f, P(stone, M_LIMESTONE), 24);
                for (int q = 0; q < 16; q++) {
                    float a = q * TAU / 16.f;
                    m.box(M4::trs(tc + V3{std::cos(a) * .92f, 6.14f, std::sin(a) * .92f}, Q::ry(-a)), {.055f, .095f, .045f}, P(stone, M_LIMESTONE));
                }
                // Smooth 24-segment standing-seam oxidized copper/slate spire + 8 raised vertical standing-seam ribs!
                const float spireBaseY = 6.44f, spireH = 1.85f, spireR = 1.04f;
                m.cone(M4::translate(tc + V3{0, spireBaseY, 0}), spireR, spireH, P(turRoof, M_ROOF), 24);
                for (int q = 0; q < 8; q++) {
                    float a = q * PI / 4.f;
                    V3 bPt = tc + V3{std::cos(a) * spireR, spireBaseY, std::sin(a) * spireR};
                    V3 tPt = tc + V3{0, spireBaseY + spireH, 0};
                    m.tube({bPt, tPt}, {.024f, .012f}, P(copperSeam, M_METAL), 6);
                }
                // Subtle patchy winter snow resting on the upper leeward slope of the spire.
                m.cone(M4::translate(tc + V3{-.03f, spireBaseY + .18f, -.03f}), spireR * .86f, spireH * .82f, P(SNOW * .86f, M_SNOW), 24);
                // Turned finial spire & burnished gold orb.
                m.cylinder(M4::translate(tc + V3{0, spireBaseY + spireH - .04f, 0}), .048f, .014f, .54f, P(slate, M_METAL), 10);
                m.sphere(M4::trs(tc + V3{0, spireBaseY + spireH + .14f, 0}, {}, V3{1, 1, 1} * .092f), P(rgb(0xd8b454), M_GOLD), 10, 8);
                for (int q = 0; q < 12; q++) {
                    float a = q * TAU / 12.f;
                    m.sphere(M4::trs(tc + V3{std::cos(a) * 1.03f, 6.32f, std::sin(a) * 1.03f}, {}, V3{1, 1, 1} * .036f),
                             P(V3{2.1f, 1.55f, .75f}, M_LAMP), 6, 4);
                }
            }
            // Evergreen Christmas garland & warm white bulbs across the storefront transom.
            m.append(stringLights(s, {{-w * .48f, 3.48f, zf + .16f}, {w * .34f, 3.48f, zf + .16f}}, 34, 2101, nullptr, .20f, true), M4{});
            for (int i = 0; i < 3; i++) {
                float x0 = -5.2f + i * 3.0f, x1 = x0 + 3.0f;
                std::vector<V3> pts;
                for (int q = 0; q <= 8; q++) {
                    float f = q / 8.f;
                    pts.push_back({mix(x0, x1, f), 3.45f - .24f * std::sin(PI * f), zf + .16f});
                }
                m.tube(pts, std::vector<float>(pts.size(), .085f), P(rgb(0x1b4a2a), M_NEEDLES), 6);
            }
            m.computeBounds();
            V3 hc = (C - u * w) + u * (w * .5f) - nrm * (d * .5f); hc.y = street;
            M4 ht = M4::trs(hc, Q::ry(yaw));
            k.add(m, ht);
            k.lights.push_back({ht.point({-1.f, 2.5f, zf + 2.2f}), V3{1.3f, .86f, .42f}, 11, .04f});
            k.lights.push_back({ht.point({4.6f, 5.2f, zf + 2.4f}), V3{1.1f, .82f, .45f}, 10, .03f});
        }

        // 2. Immediately past the corner: the 1895 Masonic Building (2-story main block + low 1-story annex).
        //    Weathered red brick, hunter-green pressed-tin Victorian bracketed cornice with smooth pediment crest,
        //    recessed multi-pane windows, dressed limestone sills, and scalloped burgundy canvas awnings.
        //    The 1-story annex front parapet wall sits at y = street + 4.35 = -0.15 m so Peek rises cleanly over it!
        {
            const V3 brick = rgb(0x763225), dgreen = rgb(0x223e30), maroon = rgb(0x64262c), brass = rgb(0xdab054),
                     stone = rgb(0xc4b8a0);
            // 2a: 2-story Masonic Hall block
            {
                const float w = 4.5f, d = 9.f, H = 5.4f, zf = d * .5f;
                MeshData m;
                m.box(M4::translate({0, H * .5f, 0}), {w * .5f, H * .5f, d * .5f}, P(brick, M_BRICK));
                for (int sd = -1; sd <= 1; sd += 2)
                    m.box(M4::translate({sd * (w * .5f - .14f), H * .5f, zf + .035f}), {.14f, H * .5f, .05f}, P(brick * .90f, M_BRICK));
                m.box(M4::translate({0, 1.48f, zf + .03f}), {w * .47f, 1.48f, .06f}, P(dgreen, M_PAINT));
                m.box(M4::translate({0, 2.98f, zf + .08f}), {w * .5f + .05f, .16f, .12f}, P(dgreen, M_PAINT));
                for (int sd = -1; sd <= 1; sd += 2) {
                    m.box(M4::translate({sd * 1.38f, 1.58f, zf + .065f}), {.65f, .88f, .016f}, P(warmGlass * .54f, M_WINDOW));
                    m.box(M4::translate({sd * 1.38f, 1.58f, zf + .08f}), {.025f, .88f, .02f}, P(dgreen, M_PAINT));
                    m.roundBox(M4::trs({sd * 1.38f, 2.48f, zf + .44f}, Q::rx(.42f)), {.74f, .045f, .52f}, .02f, P(maroon, M_CLOTH), 1);
                    m.roundBox(M4::trs({sd * 1.38f, 2.55f, zf + .42f}, Q::rx(.42f)), {.72f, .03f, .48f}, .02f, P(SNOW * .9f, M_SNOW), 1);
                }
                m.box(M4::translate({0, 1.30f, zf + .06f}), {.46f, 1.12f, .03f}, P(rgb(0x4c2818), M_BENCHWOOD));
                m.box(M4::translate({0, 1.58f, zf + .08f}), {.30f, .50f, .016f}, P(warmGlass * .52f, M_WINDOW));
                for (int sd = -1; sd <= 1; sd += 2) {
                    float ux = sd * 1.12f;
                    addArchWindow(m, ux, 4.18f, zf, .34f, .58f, dgreen, P(stone, M_LIMESTONE), P(dgreen, M_PAINT),
                                  warmGlass * .48f, 2, 2, false, {}, false);
                    m.roundBox(M4::trs({ux, 4.66f, zf + .32f}, Q::rx(.55f)), {.48f, .04f, .36f}, .02f, P(maroon, M_CLOTH), 1);
                }
                // Bracketed pressed-tin Victorian cornice + SMOOTH triangular pediment crest (ZERO jagged steps!).
                m.box(M4::translate({0, H + .18f, zf + .09f}), {w * .5f + .08f, .22f, .16f}, P(dgreen, M_PAINT));
                for (int q = -4; q <= 4; q++)
                    m.box(M4::translate({q * .52f, H - .04f, zf + .10f}), {.06f, .12f, .08f}, P(dgreen, M_PAINT));
                addTriPediment(m, 0.f, H + .38f, zf + .08f, 1.32f, .68f, .16f, P(dgreen, M_PAINT), P(dgreen * 1.25f, M_PAINT), true);
                m.torus(M4::trs({0, H + .66f, zf + .18f}, Q::rx(PI / 2)), .18f, .028f, P(brass, M_GOLD), 16, 6);
                m.roundBox(M4::translate({0, H + .40f, 0}), {w * .5f + .02f, .07f, d * .5f + .02f}, .045f, P(SNOW, M_SNOW), 2);
                m.append(stringLights(s, {{-w * .48f, H + .10f, zf + .18f}, {-1.32f, H + .38f, zf + .18f}, {0, H + 1.06f, zf + .18f}, {1.32f, H + .38f, zf + .18f}, {w * .48f, H + .10f, zf + .18f}}, 26, 2102, nullptr, .04f, true), M4{});
                m.computeBounds();
                placeMesh(m, C + u * .1f, w, d);
                V3 mc = (C + u * (w * .5f + .1f)) + nrm * 1.8f; mc.y = street + 3.6f;
                k.lights.push_back({mc, V3{1.15f, .82f, .46f}, 9, .04f});
            }
            // 2b: Low 1-story Masonic annex (Peek looks over its front parapet wall at px 902, roofline ~row 468!)
            {
                const float w = 5.6f, d = 8.f, H = 3.55f, zf = d * .5f;
                MeshData m;
                m.box(M4::translate({0, H * .5f, 0}), {w * .5f, H * .5f, d * .5f}, P(brick, M_BRICK));
                m.box(M4::translate({0, 1.42f, zf + .03f}), {w * .47f, 1.42f, .06f}, P(dgreen, M_PAINT));
                m.box(M4::translate({0, 2.86f, zf + .08f}), {w * .5f + .05f, .16f, .12f}, P(dgreen, M_PAINT));
                for (int sd = -1; sd <= 1; sd += 2) {
                    m.box(M4::translate({sd * 1.65f, 1.55f, zf + .065f}), {.78f, .92f, .016f}, P(warmGlass * .52f, M_WINDOW));
                    m.box(M4::translate({sd * 1.65f, 1.55f, zf + .08f}), {.025f, .92f, .02f}, P(dgreen, M_PAINT));
                    m.roundBox(M4::trs({sd * 1.65f, 2.42f, zf + .44f}, Q::rx(.42f)), {.86f, .045f, .52f}, .02f, P(maroon, M_CLOTH), 1);
                    m.roundBox(M4::trs({sd * 1.65f, 2.50f, zf + .42f}, Q::rx(.42f)), {.84f, .03f, .48f}, .02f, P(SNOW * .9f, M_SNOW), 1);
                }
                m.box(M4::translate({0, 1.32f, zf + .06f}), {.48f, 1.15f, .03f}, P(rgb(0x4c2818), M_BENCHWOOD));
                m.box(M4::translate({0, 1.65f, zf + .08f}), {.32f, .55f, .016f}, P(warmGlass * .50f, M_WINDOW));
                // Raised front parapet wall with dark green bracketed cornice (hides Peek's lower legs as she peeks over!)
                m.box(M4::translate({0, H + .38f, zf - .12f}), {w * .5f, .38f, .16f}, P(brick, M_BRICK));
                m.box(M4::translate({0, H + .62f, zf + .04f}), {w * .5f + .05f, .18f, .14f}, P(dgreen, M_PAINT));
                for (int q = -5; q <= 5; q++)
                    m.box(M4::translate({q * .5f, H + .46f, zf + .08f}), {.065f, .11f, .07f}, P(dgreen, M_PAINT));
                m.roundBox(M4::translate({0, H + .80f, zf - .06f}), {w * .5f + .02f, .05f, .18f}, .04f, P(SNOW, M_SNOW), 2);
                m.roundBox(M4::translate({0, H + .04f, -.2f}), {w * .49f, .05f, d * .46f}, .04f, P(SNOW, M_SNOW), 2);
                m.append(stringLights(s, {{-w * .48f, H + .54f, zf + .16f}, {w * .48f, H + .54f, zf + .16f}}, 22, 2103, nullptr, .06f, true), M4{});
                m.computeBounds();
                placeMesh(m, {2.07f, 0, -9.2f}, w, d);
            }
        }

        // 3. Down the street: the white clapboard 1871 Trempealeau Hotel — real 3D horizontal lap-clapboard relief
        //    courses, corner pilaster boards, SMOOTH angled peaked false-front gable (zero stair-steps!), recessed
        //    6-over-6 windows with forest-green louvered shutters, and paneled timber hotel entrance!
        {
            const float w = 9.2f, d = 9.f, H = 6.1f, zf = d * .5f;
            const V3 clap = rgb(0xe0dacb), fgreen = rgb(0x1b422c), woodDr = rgb(0x6e4422);
            MeshData m;
            m.box(M4::translate({0, H * .5f, 0}), {w * .5f, H * .5f, d * .5f}, P(clap, M_PAINT));
            // 3D horizontal clapboard lap-siding bevel courses across front & exposed side for crisp architectural shadow lines!
            for (int r = 0; r < 22; r++) {
                float ry = .22f + r * .265f;
                m.box(M4::translate({0, ry, zf + .018f}), {w * .5f - .16f, .09f, .022f}, P(clap * ((r & 1) ? .97f : 1.01f), M_PAINT));
                m.box(M4::translate({-w * .5f - .015f, ry, 0}), {.018f, .09f, d * .5f - .16f}, P(clap * ((r & 1) ? .97f : 1.01f), M_PAINT));
            }
            // Forest-green vertical corner pilaster trim boards & horizontal belt course.
            for (int sd = -1; sd <= 1; sd += 2)
                m.box(M4::translate({sd * (w * .5f - .09f), H * .5f, zf + .035f}), {.12f, H * .5f, .045f}, P(fgreen, M_PAINT));
            m.box(M4::translate({0, 3.05f, zf + .04f}), {w * .5f + .04f, .085f, .055f}, P(fgreen, M_PAINT));
            // SMOOTH angled triangular false-front gable parapet (replaces old 10-step jagged staircase!).
            addTriPediment(m, 0.f, H + .06f, zf - .06f, 2.85f, 1.48f, .22f, P(clap, M_PAINT), P(fgreen, M_PAINT), true);
            m.box(M4::translate({0, H + .06f, zf + .05f}), {w * .5f + .10f, .13f, .12f}, P(fgreen, M_PAINT));
            for (int q = -7; q <= 7; q++)
                m.box(M4::translate({q * .60f, H - .08f, zf + .08f}), {.055f, .10f, .07f}, P(fgreen, M_PAINT));
            m.roundBox(M4::translate({0, H + .18f, -.1f}), {w * .5f, .07f, d * .48f}, .045f, P(SNOW, M_SNOW), 2);
            // Historic painted shield medallion in the gable peak.
            m.cylinder(M4::trs({0, H + .62f, zf + .06f}, Q::rx(PI / 2)), .42f, .42f, .08f, P(fgreen, M_PAINT), 16);
            m.cylinder(M4::trs({0, H + .62f, zf + .09f}, Q::rx(PI / 2)), .30f, .30f, .06f, P(clap, M_PAINT), 16);
            // Four tall recessed 6-over-6 upper-story windows with forest-green louvered shutters!
            for (int i = 0; i < 4; i++) {
                float ux = -3.15f + i * 2.1f;
                addArchWindow(m, ux, 4.45f, zf, .38f, .76f, fgreen, P(fgreen, M_PAINT), P(fgreen, M_PAINT),
                              warmGlass * (i == 1 || i == 2 ? .54f : .38f), 2, 3, true, fgreen, false);
            }
            // Ground-floor wide multi-pane hotel parlor windows & central timber entry with transom + sidelights.
            m.box(M4::translate({0, 1.48f, zf + .03f}), {1.08f, 1.46f, .05f}, P(fgreen, M_PAINT));
            m.box(M4::translate({0, 1.24f, zf + .055f}), {.56f, 1.16f, .025f}, P(woodDr, M_BENCHWOOD));
            m.box(M4::translate({0, 1.54f, zf + .075f}), {.36f, .56f, .016f}, P(warmGlass * .52f, M_WINDOW));
            m.box(M4::translate({0, 2.52f, zf + .065f}), {.86f, .20f, .016f}, P(warmDim * .52f, M_WINDOW));
            for (int sd = -1; sd <= 1; sd += 2) {
                addArchWindow(m, sd * 2.60f, 1.62f, zf, .86f, .64f, fgreen, P(fgreen, M_PAINT), P(fgreen, M_PAINT),
                              warmGlass * .52f, 3, 2, false, {}, false);
            }
            m.append(stringLights(s, {{-w * .48f, H - .04f, zf + .16f}, {-2.85f, H - .04f, zf + .16f}, {0, H + 1.54f, zf + .16f}, {2.85f, H - .04f, zf + .16f}, {w * .48f, H - .04f, zf + .16f}}, 38, 2104, nullptr, .04f, true), M4{});
            m.computeBounds();
            placeMesh(m, C + u * 10.6f, w, d);
            V3 hc = (C + u * 15.2f) + nrm * 1.8f; hc.y = street + 2.4f;
            k.lights.push_back({hc, V3{1.2f, .86f, .48f}, 11, .04f});
        }

        // Farther river-town shops (stepped back low so the Mississippi & Queen's Bluff vista stays wide open).
        Rng r(21);
        float t = 20.4f;
        for (int n = 0; n < 4; n++) {
            BuildingOpts o; o.w = r.range(5.8f, 7.8f); o.d = 8.5f; o.h = 2.9f; o.floors = 1 + (n % 2);
            o.brick = n != 2; o.wall = rgb(n == 2 ? 0xd6cfc0 : n % 2 ? 0x6a2e24 : 0x7c3a2a);
            o.wallMat = o.brick ? M_BRICK : M_PAINT; o.awning = rgb(0x463a38);
            o.flatRoof = true; o.outline = n < 2; o.shopfront = true; o.seed = 2110u + uint32_t(n);
            place(o, C + u * t); t += o.w + .25f;
        }
        // Store sign frame over the Hankey Building shop front (the per-visit town name quad is placed by World::compose) and lamps.
        {
            V3 sp = C + u * -2.05f + nrm * .25f; sp.y = .14f;
            MeshData sg;
            sg.roundBox(M4{}, {1.38f, .36f, .05f}, .035f, P(rgb(0x281c14), M_WOOD), 2);
            sg.roundBox(M4::translate({0, .38f, .01f}), {1.41f, .04f, .07f}, .035f, P(SNOW, M_SNOW), 2);
            k.add(sg, M4::trs(sp, Q::ry(yaw)));
            k.lights.push_back({sp + nrm * 1.2f, V3{1.4f, 1.f, .55f}, 5, 0});
            M4 lp = M4::translate(C + u * -4.65f + nrm * 1.1f + V3{0, street, 0});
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
        e.highReflections = true; e.highWaterLevel = street;
        for (int b = 0; b < 4; b++) {
            V3 wp = C + u * (-3.5f + b * 4.8f) + nrm * 1.35f + V3{0, street + 1.35f, 0};
            out->highLights.push_back({wp, V3{1.75f, 1.10f, .48f} * 1.25f, 7.2f, .05f});
        }
        out->actionCenter = {2.5f, 0, -10};
        break;
    }
    // ------------------------------------------------------------------ 1 Yellowstone Falls (daylight)
    // As the photograph (Artist Point): the lens stands on a snowy spur high in the Grand Canyon of the
    // Yellowstone. Golden, snow-streaked walls fall in a V to a teal river ~127 m below the eye that winds up
    // to the Lower Falls (~760 m out); forested rims, a forested ridge behind and a decorated tree at the
    // left edge. Only Quiet cards use this plate (the owl crosses high up), so nothing walks on this ground.
    case 1: {
        envSun(e);
        e.sunDir = normalize(V3{.32f, .45f, .84f}); e.sunColor = V3{1.06f, .96f, .84f} * 3.2f;
        e.skyAmb = {.15f, .2f, .33f}; e.groundAmb = {.2f, .17f, .14f}; e.rim = {.4f, .45f, .6f};
        e.sky.zenith = {.025f, .09f, .36f}; e.sky.horizon = {.36f, .55f, .86f}; e.sky.groundHaze = {.5f, .64f, .86f};
        e.sky.sunDir = e.sunDir; e.sky.clouds = .1f; e.sky.cloudShade = .2f;
        e.fog = {{.55f, .66f, .86f}, .00005f, 0, 300}; e.climate = .3f; e.exposure = 1.05f;
        // River centreline x(d), traced from the photograph through the lens (the river is ~127 m below the eye).
        static const V2 bend[] = {{0, -20}, {250, -22}, {316, -27}, {384, -42}, {473, -15}, {617, 0}, {700, -12}, {763, -24},
                                  {900, -45}, {1200, -80}, {1700, -30}, {2400, 80}, {9000, 80}};
        auto cx = [](float d) {
            for (size_t q = 1; q < std::size(bend); q++) if (d < bend[q].x) {
                float t = (d - bend[q - 1].x) / (bend[q].x - bend[q - 1].x); return mix(bend[q - 1].y, bend[q].y, smooth(t));
            }
            return bend[std::size(bend) - 1].y;
        };
        // The river steps up 96 m at the falls; beyond 1.9 km the upper canyon shallows into the plateau.
        auto floorAt = [](float d) {
            float lower = -127 + 9 * smoothstep(250, 740, d), upper = -22 + 12 * smoothstep(770, 1800, d);
            return mix(lower, upper, smoothstep(759, 764, d));
        };
        auto halfW = [](float d) { return mix(9.f, 14.f, smoothstep(740, 780, d)); };
        // Rims: the right ~44 m above the eye, the left ~20-34 m; the land rises to a forested ridge 3 km out.
        auto plateau = [](float x, float d, float side) {
            float rim = side > 0 ? 44.f : mix(18.f, 34.f, smoothstep(120, 420, d));
            return rim + 12 * fbm2(x * .006f, d * .006f, 3, 111) + std::max(0.f, d - 1100) * .14f * (.75f + .5f * fbm2(x * .0012f, d * .0012f, 2, 112));
        };
        // The river channel, rebuilt from photographs of the Lower Falls (Artist, Lookout and Red Rock Points, the
        // brink, winter mist). The water surface is drawn on its own, stepping down the river, so the shoreline is
        // where it cuts the banks. Each bank wanders, is pinched by talus fans at the gully mouths (where the
        // rapids are) and opened by gravel bars; the bed shelves away under the water; scree aprons rise from the
        // waterline to the feet of the cliffs.
        const float lipD = 761.5f;   // the brink of the falls
        auto waterAt = [lipD](float d) {
            return d < lipD ? -126.5f + 9 * smoothstep(250, 740, d) : -21.5f + 12 * smoothstep(770, 1800, d);
        };
        struct Fan { float d, side, reach, len; };
        std::vector<Fan> fans;
        { Rng fr(131); for (int q = 0; q < 18; q++) fans.push_back({fr.range(255, 705), (q & 1) ? 1.f : -1.f, fr.range(.28f, .62f), fr.range(14, 36)}); }
        auto shore = [=](float d, float side) {   // the water's half-width on one side of the centreline
            float hw = halfW(d), w = hw * (1 + .2f * noise1(d * .021f + side * 13, 131) + .08f * noise1(d * .09f + side * 5, 132));
            for (auto& f : fans) if (f.side == side) { float t = (d - f.d) / f.len; w -= hw * f.reach * std::exp(-t * t * 2.5f); }
            return std::max(w, hw * .35f);
        };
        // Steep scree, or a low gravel bar.
        auto bankSlope = [](float d, float side) { return mix(.24f, .85f, smoothstep(-.3f, .35f, noise1(d * .018f + side * 7, 133))); };
        auto channel = [=](float x, float d) {   // the bed under the water, the scree above it
            float c = cx(d), side = x < c ? -1.f : 1.f, u = std::fabs(x - c), sw = shore(d, side), wl = waterAt(d);
            if (u < sw) {
                float t = u / sw, D = 2.f + 1.4f * (.5f + .5f * noise1(d * .03f, 134));
                return wl - .15f - D * (1 - t * t) + .35f * noise2(x * .4f, d * .4f, 135) * t;   // rocks break the surface at the edge
            }
            float e = u - sw;
            return wl - .15f + bankSlope(d, side) * e + .3f * noise2(x * .6f, d * .6f, 136) * smoothstep(0, 2, e)
                   + 1.4f * fbm2(x * .07f, d * .07f, 3, 137) * smoothstep(0, 12, e);
        };
        auto smaxf = [](float a, float b, float k) { float h = clamp(.5f + .5f * (a - b) / k, 0.f, 1.f); return mix(b, a, h) + k * h * (1 - h); };
        // The falls hang in a notch (as the photographs): either side of the curtain the rock at the brink's level
        // stands forward as a buttress, dark and wet on the west, pale yellow on the east, so the 96 m step from
        // the gorge to the upper river runs round the curtain as a slot that opens toward the viewer. stepAt(x)
        // is where the step stands for each x: behind the curtain at 759 m, coming forward along the slot's walls
        // to the buttresses' ragged fronts.
        const float xF = cx(764);
        auto stepAt = [=](float x) {
            float a = std::fabs(x - xF), west = x < xF ? 1.f : 0.f, a0 = 16.5f;
            float s = a < a0 ? 759.f : 759 - (a - a0) * 2.3f + 1.6f * noise1(a * .45f + west * 9, 152) * smoothstep(a0, a0 + 3, a);
            return std::max(s, mix(741.f, 733.f, west) + 5 * noise1(x * .07f, 151));
        };
        auto floorX = [=](float x, float d) {   // floorAt, with the step following the notch
            if (d < 725 || d > 770) return floorAt(d);
            float lower = -127 + 9 * smoothstep(250, 740, d), upper = -22 + 12 * smoothstep(770, 1800, d), s = stepAt(x);
            return mix(lower, upper, smoothstep(s, s + 5, d));
        };
        auto H = [=](float x, float z) {
            float d = std::max(-z, 0.f), c = cx(d), side = x < c ? -1.f : 1.f, u = std::fabs(x - c);
            float w0 = halfW(d), top = plateau(x, d, side);
            float fl = mix(floorX(x, d), top - 40, smoothstep(1900, 2700, d));
            // Ribs and gullies run down the walls: ridged noise along the canyon makes buttresses; their crests break
            // into pinnacles (rows of spires) and they start and stop at different heights.
            float wob = .35f * noise1(u * .02f + side * 9, 117);
            float r1 = 1 - std::fabs(noise1(d * .045f + wob + side * 31.f, 113)), r2 = 1 - std::fabs(noise1(d * .11f + wob * 2 + side * 17.f, 114));
            float r3 = 1 - std::fabs(noise1(d * .23f + wob * 3 + side * 5.f, 118));
            float crest = .6f + .4f * std::fabs(noise1(u * .11f + d * .013f + side * 3, 119));
            float reach = .5f + .5f * smoothstep(-.3f, .4f, noise2(d * .02f, u * .025f + side * 4, 120));
            float ribs = (20 * r1 * r1 * r1 * crest * reach + 8 * r2 * r2 * crest + 3.5f * r3 * r3) * smoothstep(w0, w0 + 25, u);
            // As the photograph the left wall is steep and spired; the right one is gentler (snowy slopes above
            // the cliffs) until it closes in round the falls.
            float steep = (side > 0 ? mix(.95f, 1.6f, smoothstep(450, 680, d)) : 1.45f) + .35f * fbm2(d * .008f, u * .012f + side * 5, 2, 115);
            // The cliff line meets the channel's scree apron in a rounded foot (smooth maximum).
            float wall = fl + steep * (u + ribs - w0 - 4);
            float y = d < 1900 ? smaxf(wall, mix(channel(x, d), fl, smoothstep(1700, 1900, d)), 3) : std::max(wall, fl);
            y = fl + mix(y - fl, terrace(y - fl, 9 + d * .012f), .3f * smoothstep(4, 14, y - fl));   // ledges that hold snow
            float k2 = 10, hm = clamp(.5f + .5f * (top - y) / k2, 0.f, 1.f); y = mix(top, y, hm) - k2 * hm * (1 - hm);  // soft rim
            // The spur under the lens: level snow out to an edge 5-8 m ahead, then a sheer drop into the gorge.
            float de = x < -2 ? 5.3f + (-2 - x) * 1.22f : 5.3f - (x + 2) * 2.f;
            float spur = d < de ? .1f * fbm2(x * .35f, z * .35f, 2, 15) - .05f * std::max(0.f, x + 6) : -(d - de) * 4.f;
            return std::max(y, spur);
        };
        auto paint = [=](float x, float y, float z, V3 n) {
            float d = std::max(-z, 0.f), c = cx(d), u = std::fabs(x - c), fl = floorAt(d), side = x < c ? -1.f : 1.f;
            if (d < 30 && y > -3) return Paint{SNOW, M_SNOW};
            float wl = waterAt(d);
            if (d > 200 && d < 1900 && u < 90 && y < wl + 3 && y > wl - 6 && n.y > .45f) {   // the river's edge (not the step under the brink)
                float g = .5f + .5f * noise2(x * .8f, d * .8f, 144);
                if (y < wl - .1f) return Paint{mix(rgb(0x3c3e36), rgb(0x5c5c50), g), M_RIVERBED};               // the bed
                float wet = smoothstep(wl + .7f + .6f * g, wl, y);                                               // spray-wet stones
                if (wet > .35f) return Paint{mix(rgb(0x5a564c), rgb(0x2e2c27), wet), M_RIVERBED};
                return Paint{mix(rgb(0x9a9284), rgb(0xc2b8a4), g), M_TUFF};                                     // gravel and scree
            }
            float top = plateau(x, d, side), flX = floorX(x, d);
            if (d > 1300 || y > top - 5 || (n.y > .8f && y > flX + 50)) return d > 120 ? Paint{rgb(0x16301f), M_FORESTFAR} : Paint{SNOW * .97f, M_SNOW};
            float a = .5f + .5f * noise2(x * .012f + d * .004f, y * .025f, 141), b = .5f + .5f * noise2(x * .03f, y * .06f + d * .01f, 142);
            V3 col = mix(mix(rgb(0xb89a68), rgb(0xd6ccb4), a * a), rgb(0x8e6a4a), b * b * .85f);
            col = mix(col, rgb(0x8a8478), smoothstep(.55f, .85f, noise2(x * .02f + 7, y * .04f, 143)) * .5f);  // grey patches
            // Low down: pale scree aprons, darker wet rock on the steep faces.
            col = mix(col, n.y > .6f ? rgb(0xbcae96) : rgb(0x6e6658), smoothstep(fl + 35, fl + 4, y) * .6f);
            // Round the falls (as the photographs) the west wall is dark grey-brown rhyolite, the east wall pale yellow.
            float nearFalls = smoothstep(560, 700, d) * (1 - smoothstep(820, 900, d));
            col = mix(col, side < 0 ? rgb(0x5a4e44) : rgb(0xd6c08a), nearFalls * (side < 0 ? .55f : .4f));
            // The notch: the west buttress dark and wet nearly to the brink, the east one pale cream above wet grey
            // streaks; the headwall behind the curtain black-green with spray.
            float aF = std::fabs(x - xF), notch = smoothstep(722, 738, d) * (1 - smoothstep(770, 790, d)) * smoothstep(46, 26, aF);
            float streak = .5f + .5f * noise2(x * .35f, y * .02f, 153), lowF = smoothstep(fl + 75, fl + 10, y);
            if (x < xF) col = mix(col, mix(rgb(0x3a3631), rgb(0x2a2b27), streak), notch * .85f);
            else col = mix(mix(col, rgb(0xe2d2a0), notch * .5f), mix(rgb(0x6a675c), rgb(0x4a4c44), streak), notch * lowF * (.45f + .4f * streak));
            if (d > 745 && aF < 17.5f) col = mix(col, rgb(0x2c322c), .8f * smoothstep(745, 757, d));   // the wet headwall behind the falls
            return Paint{col, M_TUFF};
        };
        // The coarse grids sink under the channel corridor, which is built again below at fine resolution.
        auto sink = [=](float x, float z) {
            float d = -z, u = std::fabs(x - cx(d));
            return 60 * smoothstep(240, 252, d) * (1 - smoothstep(1088, 1100, d)) * smoothstep(58, 52, u);
        };
        // The spray soaks the notch (no snow holds there): all of the west side, the east buttress only low down
        // and close to the curtain.
        auto wetAt = [=](float x, float y, float d) {
            float aF = std::fabs(x - xF), w = smoothstep(46, 24, aF) * smoothstep(724, 742, d) * (1 - smoothstep(768, 785, d));
            return x < xF ? w : w * std::max(smoothstep(floorAt(d) + 80, floorAt(d) + 20, y), smoothstep(24, 18, aF));
        };
        auto Hc = [=](float x, float z) { return H(x, z) - sink(x, z); };
        k.stat.grid(-40, -16, 12, 1, 130, 43, H, paint);
        // Photo-first (session 9, the user: photorealistic backgrounds compared with the real places): beyond the spur
        // the card is the National Park Service's winter photograph of the Lower Falls from Lookout Point (public
        // domain), its falls and river animated by the sky shader as the original animated its plates. The 3D gorge
        // below (sessions 4-8) is kept behind kGorge3D.
        constexpr bool kGorge3D = false;
        if (!kGorge3D) {
            e.backdrop = {3, 0, 0, .5f, 1.f, {1, 1, 1}, 0};
            e.sunColor = V3{1.f, 1.f, 1.05f} * 1.1f; e.skyAmb = {.5f, .54f, .62f}; e.groundAmb = {.42f, .42f, .46f};
            e.sky.horizon = {.8f, .82f, .86f}; e.sky.zenith = {.62f, .66f, .74f}; e.sky.groundHaze = {.78f, .8f, .84f};
            e.exposure = 1.f; e.climate = .5f; e.saturation = .85f;
            // Photo-aligned swirling plunge-pool mist at the foot of the Lower Falls (card px ~650, 474) to softly
            // mask the motion transition from vertical plunging water to downstream river flow without reading opaque.
            out->spray.push_back({lens.at(650, 474, 220), 14.5f, 18.f, normalize(V3{-.34f, .24f, .91f}), .11f});
        } else {
            k.stat.grid(-220, -320, 220, -14, 352, 204, Hc, paint);
            k.stat.grid(-620, -900, 620, -318, 496, 291, Hc, paint);
            k.stat.grid(-1400, -2000, 1400, -898, 350, 220, Hc, paint);
            k.stat.grid(-9000, -9000, 9000, -1996, 300, 140, H, paint);
            {   // The channel corridor: 0.75 m across, 1 m along, following the river from 238 m to 1102 m.
                MeshData ch; const float d0 = 238, du = .75f; const int nu = 160, nd = 864;
                for (int j = 0; j <= nd; j++) {
                    float d = d0 + j, c = cx(d);
                    for (int q = 0; q <= nu; q++) { float x = c - 60 + q * du; ch.add({x, H(x, -d), -d}, {0, 1, 0}, Paint{}); }
                }
                auto P3 = [&](int j, int q) { j = std::clamp(j, 0, nd); q = std::clamp(q, 0, nu); auto& v = ch.v[size_t(j * (nu + 1) + q)]; return V3{v.p[0], v.p[1], v.p[2]}; };
                for (int j = 0; j <= nd; j++) for (int q = 0; q <= nu; q++) {
                    V3 n = normalize(cross(P3(j - 1, q) - P3(j + 1, q), P3(j, q + 1) - P3(j, q - 1)));
                    if (n.y < 0) n = -n;
                    auto& v = ch.v[size_t(j * (nu + 1) + q)];
                    Paint p = paint(v.p[0], v.p[1], v.p[2], n);
                    v.n[0] = n.x; v.n[1] = n.y; v.n[2] = n.z;
                    v.c[0] = toSrgb8(p.color.x); v.c[1] = toSrgb8(p.color.y); v.c[2] = toSrgb8(p.color.z); v.c[3] = p.mat;
                    if (p.mat == M_TUFF) setRockWet(v, wetAt(v.p[0], v.p[1], -v.p[2]));
                }
                for (int j = 0; j < nd; j++) for (int q = 0; q < nu; q++) { uint32_t a = uint32_t(j * (nu + 1) + q), b = a + nu + 1; ch.quad(a, b, b + 1, a + 1); }
                k.stat.append(ch, M4{});
            }
            {   // The river's surface in two reaches, below the falls and above the brink, reaching 7 m under each bank.
                // Its flow (setWaterFlow): downstream along the traced centreline, fastest mid-channel and where the fans
                // pinch it (the rapids, with their whitewater); white below the falls and pushed out from the foot of the
                // curtain across the plunge pool; a white line along the shore; above the brink the river quickens
                // into the smooth green tongue that pours over the lip.
                const V2 foot{cx(756), -756.f};
                for (int reach = 0; reach < 2; reach++) {
                    const float a = reach ? lipD : 240.f, b = reach ? 1100.f : lipD;
                    const int nd = int(b - a), nu = 28;
                    const uint32_t base = uint32_t(water.v.size());
                    for (int j = 0; j <= nd; j++) {
                        float d = mix(a, b, j / float(nd)), c = cx(d), wl = waterAt(reach ? std::max(d, lipD + .01f) : std::min(d, lipD - .01f));
                        float swL = shore(d, -1), swR = shore(d, 1);
                        float tx = (cx(d - 2) - cx(d + 2)) / 4, tl = std::sqrt(tx * tx + 1);
                        V2 dir{tx / tl, 1 / tl};
                        float pinch = clamp(2 * halfW(d) / std::max(swL + swR, 1.f), .8f, 1.9f);
                        for (int q = 0; q <= nu; q++) {
                            float s2 = q / float(nu) * 2 - 1, sw = s2 < 0 ? swL : swR, x = c + s2 * (sw + 7), z = -d;
                            float af = std::min(std::fabs(x - c) / std::max(sw, 1.f), 1.f);
                            float speed = (reach ? mix(2.2f, 5.5f, smoothstep(lipD + 70, lipD, d)) : 2.6f * pinch) * (1 - .75f * af * af)
                                          * (.85f + .3f * (.5f + .5f * noise2(x * .05f, d * .05f, 256)));
                            V2 vel{dir.x * speed, dir.y * speed};
                            // Rapids (as the photographs, the river below the falls is white water more than it is green):
                            // large reaches of rough water, inside them streaks along the current and standing waves
                            // across it.
                            float riffle = smoothstep(.25f, .7f, .5f + .5f * noise2(x * .09f, d * .035f, 257));
                            float streak = .5f + .5f * noise2((x - c) * .3f, d * .03f, 258), waves = .5f + .5f * noise2((x - c) * .07f, d * .25f, 259);
                            float rough = smoothstep(.35f, .75f, .6f * streak + .4f * waves);
                            float foam = .15f + .8f * riffle * rough * (.6f + .4f * smoothstep(1.05f, 1.45f, pinch)) + .6f * rough * smoothstep(1.1f, 1.55f, pinch)
                                         + .55f * smoothstep(.78f, 1.f, af);
                            if (!reach) {
                                foam += .95f * std::exp(-(lipD - d) / 150.f);
                                V2 r{x - foot.x, z - foot.y}; float rl = std::max(std::sqrt(r.x * r.x + r.y * r.y), 1.f), pool = smoothstep(60, 15, rl);
                                vel = V2{mix(vel.x, r.x / rl * 4.5f, pool), mix(vel.y, r.y / rl * 4.5f, pool)};
                                foam = std::max(foam, pool);
                            } else foam *= .1f + .6f * smoothstep(lipD + 4, lipD + 30, d);   // the tongue above the brink runs glassy
                            uint32_t vi = water.add({x, wl, z}, {0, 1, 0}, Paint{rgb(0x34544a), M_WATER});
                            setWaterFlow(water.v[vi], vel, std::min(foam, 1.f), std::max(0.f, wl - H(x, z)));
                        }
                    }
                    for (int j = 0; j < nd; j++) for (int q = 0; q < nu; q++) {
                        uint32_t i0 = base + uint32_t(j * (nu + 1) + q), i1 = i0 + nu + 1; water.quad(i0, i1, i1 + 1, i0 + 1);
                    }
                }
            }
            // The Lower Falls: a curtain from the lip to the plunge pool, set in the notch, and its spray cloud.
            {
                V3 base{cx(764), floorAt(700) - .5f, -764};
                float fallH = floorAt(800) + .5f - base.y;
                k.add(plungeFalls(s, 101, 30, 44, fallH, rgb(0x2e302a)), M4::translate(base));
                V3 dn{cx(700) - cx(756), 0, 56};
                out->spray.push_back({{cx(756), waterAt(756), -756}, 44, fallH, normalize(dn)});
            }
            {   // Spruce on the talus down to the water, mostly on the east bank (as the photographs).
                Rng r(7);
                const GpuMesh* sp[3][3]; for (int v = 0; v < 3; v++) for (int dl = 0; dl < 3; dl++) sp[v][dl] = k.spruceMesh(v, 0, .3f, dl);
                for (int n = 0, tries = 0; n < 500 && tries < 20000; tries++) {
                    float d = r.range(250, 715), side = r.uni() < .75f ? 1.f : -1.f, x = cx(d) + side * (shore(d, side) + r.range(3, 45));
                    float y = H(x, -d), wl = waterAt(d);
                    float gx = H(x + 1.5f, -d) - H(x - 1.5f, -d), gz = H(x, -d - 1.5f) - H(x, -d + 1.5f);
                    if (std::sqrt(gx * gx + gz * gz) / 3 > .95f || y < wl + 1.5f || y > wl + 70) continue;
                    float sc = r.range(.7f, 1.4f);
                    SetInst i; i.mesh = sp[r.below(3)][k.lod({x, y, -d}, sc * 10)];
                    i.m = M4::trs({x, y - .3f, -d}, Q::ry(r.range(0, TAU)), {sc, sc * r.range(.9f, 1.2f), sc});
                    i.var = r.uni(); i.tint = V3{.58f, .68f, .62f} * r.range(.8f, 1.05f); k.inst.push_back(i);
                    n++;
                }
            }
            // Dark spruce forest on both rims, thinning down the upper slopes.
            {
                Rng r(1);
                const GpuMesh* sp[3][3]; for (int v = 0; v < 3; v++) for (int dl = 0; dl < 3; dl++) sp[v][dl] = k.spruceMesh(v, 0, .3f, dl);
                for (int n = 0, tries = 0; n < 4200 && tries < 90000; tries++) {
                    float d = r.range(60, 1800), x = r.range(-1, 1) * (40 + d * .68f);
                    float y = H(x, -d), top = plateau(x, d, x < cx(d) ? -1.f : 1.f);
                    float gx = H(x + 2, -d) - H(x - 2, -d), gz = H(x, -d - 2) - H(x, -d + 2);
                    float slope = std::sqrt(gx * gx + gz * gz) / 4;
                    if (y < top - 45 || slope > (y > top - 6 ? .9f : .6f)) continue;
                    float sc = r.range(1.0f, 1.7f);
                    SetInst i; i.mesh = sp[r.below(3)][k.lod({x, y, -d}, sc * 10)]; i.m = M4::trs({x, y - .4f, -d}, Q::ry(r.range(0, TAU)), {sc, sc * r.range(.9f, 1.15f), sc});
                    i.var = r.uni(); i.tint = V3{.62f, .72f, .66f} * r.range(.8f, 1.05f); k.inst.push_back(i);
                    n++;
                }
            }
        }
        // Lower Falls from Lookout Point (clean natural winter photograph — no artificial foreground tree).
        out->actionCenter = {-20, -70, -330};
        out->quietShadowRadius = 260; out->shadowFarFocus = {-20, -40, -900}; out->shadowFarRadius = 650;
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
            // The valley as the photographs: walls rising right behind the far bank (outside the view nearer than
            // ~45 m, so the beach, river, tree and fire are untouched), opening into a V with sky above it.
            float W = overlook ? 150 + .35f * d : 22 + .16f * d;
            float e = polyDist(c.valley, x, z) - W;
            float n4 = .5f + .5f * fbm2(x * .0035f, z * .0035f, 4, 64);
            float hills = (overlook ? 120.f : 34.f) * smoothstep(-W * .35f, W * .35f, e) * (.55f + .45f * fbm2(x * .012f, z * .012f, 4, 63));
            // Overlook: walls from 40 m below to 160 m above the camera, the left side the higher (as the photograph).
            float raw = overlook ? 0.f : smoothstep(0, 30, e) * (150 + 200 * n4);
            float close = 0;
            if (overlook) return h;   // moonlit Zion canyon walls come from the photographic backdrop (id 6)
            float cliff = raw > 1 ? terrace(raw + 25 * fbm2(x * .02f, z * .02f, 3, 65), 46) : raw;
            if (!overlook) return h;   // the walls are the photograph (the backdrop) beyond the far bank
            return h + hills + std::max(cliff, close);
        };
        auto paint = [c, overlook](float x, float y, float z, V3 n) {
            float d = std::max(-z, 0.f);
            float floorY = overlook ? -.6f - 600 * smoothstep(6.5f, 45, d) * (1 - smoothstep(1600, 3100, d)) : 0.f;
            float rel = y - floorY;
            if (!overlook && d < 120 && rel < 2.5f) {
                float dr = polyDist(c.river, x, z);
                if (dr < c.half + .2f && y < -.25f) return Paint{rgb(0x3a3a36), M_RIVERBED};               // river bed
                float g = noise2(x * 1.7f, z * 1.7f, 66);
                if (rel > .45f && g > .35f && n.y > .8f) return Paint{SNOW * .92f, M_SNOW};                // snow patches on the far bank
                return Paint{mix(rgb(0x7a5a46), rgb(0x9a7458), .5f + .5f * g), M_SAND};                   // red-tan sand
            }
            if (overlook && rel < 4.f) return Paint{rgb(0x161418), M_SNOWSCRUB};  // dark night promontory rim
            if (n.y < .6f) {  // sandstone face: grey-brown and rust strata as the photographs, the high walls capped with pale Navajo sandstone
                V3 red = mix(rgb(0x6a4638), rgb(0x8e6450), .5f + .5f * noise2(x * .01f, z * .01f, 69));
                float cap = overlook ? smoothstep(-10, 60, y + 25 * noise2(x * .02f, z * .02f, 70))
                                     : smoothstep(250, 360, rel + 50 * noise2(x * .006f, z * .006f, 70));
                return Paint{mix(red, rgb(0xb8a496), cap), M_SANDSTONE};
            }
            if (!overlook && d >= 120 && rel < 15) return Paint{rgb(0x2a1e18), M_SNOWSCRUB};  // the far valley floor: dark brush
            return Paint{SNOW * (rel > 50 ? .85f : .42f), M_SNOWSCRUB};  // ledges (snowy) and low talus (mostly brush)
        };
        k.stat.grid(-46, -72, 46, 4, 184, 152, H, paint);
        if (overlook) {
            // Overlook at night: Zion's snow-dusted sandstone walls (NPS, public domain) by moonlight against the pure
            // black starry night sky, matching the Zion river plates (6-9, 15).
            e.backdrop = {6, -40, 145, .67f, .52f, {.58f, .66f, .92f}, 0, .48f};
        } else {
            // Beyond the near bank (72 m) the valley is the National Park Service's photograph of the Towers of the
            // Virgin in spring snow (public domain), graded to moonlight; the night sky shows above its skyline.
            // Each plate sees a different stretch of it.
            float shift = plate == 6 ? -60.f : plate == 7 ? -200.f : plate == 8 ? -128.f : plate == 9 ? -30.f : -250.f;
            e.backdrop = {4, shift, -180, .6f, .55f, {.62f, .7f, .95f}, 0, .45f};
        }
        if (overlook) {
            e.sky.horizon = e.sky.groundHaze = e.sky.zenith;  // pure black down to the dark canyon floor
            e.fog = {e.sky.zenith, .0009f, 0, 150};  // the canyon floor melts into the black sky
            e.sunDir = normalize({.35f, .6f, .72f});
        }
        if (!overlook) {
            water.grid(-46, -72, 46, 4, 184, 152, [](float, float) { return -.32f; }, [](float, float, float, V3) {
                return Paint{rgb(0x2a5458), M_WATER}; });   // finely subdivided flowing river sheet
            e.reflections = true; e.waterLevel = -.32f; e.waterGlow = .22f;
        }
        // The grand tree (and presents): Plate 5 (Santa's Sleigh overlook) uses the Elf-decorated fir (Session 15 Item 3.2)!
        V3 tb = k.G(c.tx, c.ty); if (overlook) tb.y = -.6f;
        {
            M4 t = M4::translate(tb);
            if (overlook) k.add(elfDecoratedTree(s, 5005u, c.th, &k.lights, &t, true), t);
            else k.add(grandTree(s, 5000u + uint32_t(plate), c.th, &k.lights, &t), t);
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
            struct Stone { float x, z, r; }; std::vector<Stone> stones;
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
                if (dr < c.half + .3f) stones.push_back({p.x, p.z, sz * 1.15f});
            }
            // The river's flow, written into the water sheet (setWaterFlow): it runs toward the lens down the
            // polyline, fastest mid-channel, with slow eddies, parting round each stone (potential flow round a
            // cylinder) and trailing a foam wake behind it; the depth is the water over the bed.
            for (auto& v : water.v) {
                if (v.c[3] != M_WATER) continue;
                float x = v.p[0], z = v.p[2];
                float best = 1e9f; V2 tan{0, 1};
                for (size_t q = 0; q + 1 < c.river.size(); q++) {
                    V2 a = c.river[q], b = c.river[q + 1];
                    float dx = b.x - a.x, dz = b.y - a.y, L2 = dx * dx + dz * dz;
                    float t = clamp(((x - a.x) * dx + (z - a.y) * dz) / std::max(L2, 1e-4f), 0.f, 1.f);
                    float ex = a.x + dx * t - x, ez = a.y + dz * t - z, d2 = ex * ex + ez * ez;
                    if (d2 < best) { best = d2; float L = std::sqrt(L2); tan = {-dx / L, -dz / L}; }
                }
                float dr = std::sqrt(best), across = clamp(1 - (dr / c.half) * (dr / c.half), .12f, 1.f);
                float swirl = .45f * noise2(x * .25f, z * .25f, 251);
                V2 dir{tan.x * std::cos(swirl) - tan.y * std::sin(swirl), tan.x * std::sin(swirl) + tan.y * std::cos(swirl)};
                float speed = 1.35f * across * (.8f + .4f * (.5f + .5f * noise2(x * .1f, z * .1f, 252)));
                V2 U{dir.x * speed, dir.y * speed}, vel = U;
                float foam = .12f * (.5f + .5f * noise2(x * .6f, z * .6f, 253));
                for (auto& st : stones) {
                    float rx = x - st.x, rz = z - st.z, r2 = std::max(rx * rx + rz * rz, st.r * st.r), rl = std::sqrt(r2);
                    if (rl > st.r * 6) continue;
                    float hx = rx / rl, hz = rz / rl, ud = U.x * hx + U.y * hz, k2 = st.r * st.r / r2;
                    vel.x -= k2 * (2 * ud * hx - U.x); vel.y -= k2 * (2 * ud * hz - U.y);
                    float along = (rx * U.x + rz * U.y) / std::max(speed, .05f), lat = std::fabs(rx * U.y - rz * U.x) / std::max(speed, .05f);
                    // The pillow piles up on the upstream face; the wake trails downstream.
                    foam += .9f * smoothstep(st.r * 1.6f, st.r, rl) * clamp(.35f - along / st.r, .15f, 1.f);
                    if (along > 0) foam += .8f * std::exp(-along / 2.2f) * std::exp(-lat * lat / (st.r * st.r * 1.4f));
                }
                float depth = std::max(0.f, -.32f - H(x, z));
                setWaterFlow(v, vel, std::min(foam, 1.f), depth);
                Paint deep{rgb(0x284842), M_WATER}; v.c[0] = toSrgb8(deep.color.x); v.c[1] = toSrgb8(deep.color.y); v.c[2] = toSrgb8(deep.color.z);
            }
            // Sandstone boulders at the near water's edge.
            for (int n = 0; n < 3; n++) {
                V3 p = k.G(1060.f + n * 90, 470.f + n * 22); if (polyDist(c.river, p.x, p.z) < c.half + .5f) continue;
                k.add(rock(s, 5300u + uint32_t(n), {r.range(.4f, .7f), r.range(.25f, .4f), .45f}, 0, M_ROCK, rgb(0x4e4842)), M4::trs(p, Q::ry(r.range(0, 6))));
            }
        }
        // Juniper and pinyon dotting the talus below the walls; on the river plates, a dark band of them and willow
        // along the far edge of the valley floor, where it meets the photograph.
        for (int n = 0, tries = 0; n < 700 && tries < 9000; tries++) {
            float d = overlook ? r.range(60, 900) : r.range(50, 71);
            V3 p{r.range(-1, 1) * (20 + d * .75f), 0, -d};
            float W = overlook ? 150 + .35f * d : 34 + .3f * d, ev = polyDist(c.valley, p.x, p.z) - W;
            if (overlook && (ev < -W * .3f || ev > 30)) continue;
            if (!overlook && polyDist(c.river, p.x, p.z) < c.half + 1) continue;
            p.y = H(p.x, p.z) - .2f;
            addI(juniperM[r.below(2)], p, r.range(.4f, .95f) * (overlook ? 1 + d * .002f : 2.2f), r.range(0, TAU), V3{.45f, .55f, .45f});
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
    // ------------------------------------------------------------------ 3 Lantern Court (aerial: cabin village at dusk)
    // As the photograph: a drone's view down on log cabins round a snowy court with a big lit tree, the red
    // lodge at the back and frosted spruce forest all round. Only Quiet cards use this plate and nothing walks
    // or flies here, so the lens rises to 45 m and pitches 30 degrees down; everything is placed by tracing the
    // photograph through that camera.
    case 3: {
        envFrostDusk(e); e.climate = .35f; e.exposure = .95f; e.bloom = 1.4f;
        e.sunDir = normalize(V3{-.4f, .22f, -.9f}); e.sunColor = V3{1.3f, .8f, .55f} * .45f;   // last light behind the forest
        e.skyAmb = {.24f, .32f, .56f}; e.groundAmb = {.15f, .19f, .32f};
        e.fog = {{.3f, .38f, .56f}, .003f, 0, 45};
        const float pitch = -30 * PI / 180, eyeH = 45;
        out->camPitch = pitch; out->camPos = {0, eyeH - lens.eye, 0}; k.eye = {0, eyeH, 0}; k.lodScale = .45f;
        const Q look = Q::rx(pitch), unlook = Q::rx(-pitch);
        // Photograph pixel -> snow ground (y = 0) through the raised lens, and world -> pixel.
        auto A = [=](float px, float py) {
            V3 d = look.rotate({(px - 640) / lens.focal, (lens.horizon - py) / lens.focal, -1});
            float t = eyeH / -d.y; return V3{d.x * t, 0, d.z * t};
        };
        auto toPx = [=](V3 p) {
            V3 c = unlook.rotate(p - V3{0, eyeH, 0});
            return V2{640 + c.x * lens.focal / -c.z, lens.horizon - c.y * lens.focal / -c.z};
        };
        // Open snow round the cabins and the court, traced on the photograph; the forest fills everything else.
        static const std::vector<std::vector<V2>> open = {
            {{525, 292}, {700, 292}, {682, 360}, {745, 440}, {765, 600}, {552, 600}, {545, 430}, {560, 330}},  // court, road, tree
            {{250, 380}, {548, 350}, {565, 556}, {262, 578}},     // cabin A
            {{735, 345}, {1050, 350}, {1050, 530}, {735, 525}},   // cabin B
            {{232, 222}, {425, 222}, {425, 340}, {232, 345}},     // cabin C
            {{300, 335}, {425, 330}, {430, 385}, {290, 400}},     // snow between A and C
            {{308, 155}, {405, 155}, {405, 238}, {308, 238}},     // cabin D
            {{505, 175}, {730, 175}, {730, 300}, {505, 300}},     // the lodge
            {{745, 128}, {875, 128}, {875, 218}, {745, 218}},     // cabin F
            {{450, 108}, {515, 108}, {515, 168}, {450, 168}},     // cabin E
            {{552, 545}, {1160, 512}, {1170, 640}, {540, 640}}};  // open foreground (a few young trees)
        static const std::vector<V2> road = {{585, 640}, {712, 640}, {700, 470}, {662, 330}, {650, 290}, {596, 290}, {588, 330}, {600, 470}};
        auto isOpen = [=](V3 p) { V2 q = toPx(p); for (auto& poly : open) if (inPoly(q, poly)) return true; return false; };
        auto H = [](float x, float z) { return .35f * fbm2(x * .04f, z * .04f, 3, 31) * smoothstep(-25, -60, z) + .1f * fbm2(x * .3f, z * .3f, 2, 34); };
        k.stat.grid(-150, -280, 150, -12, 300, 268, H, [=](float x, float, float z, V3) {
            return inPoly(toPx({x, 0, z}), road) ? Paint{V3{.8f, .84f, .92f}, M_SNOW} : Paint{SNOW, M_SNOW};
        });
        // Cabins: each from the two ends of its front wall's foot on the photograph.
        auto put = [&](V2 l, V2 r, BuildingOpts o) {
            V3 a = A(l.x, l.y), b = A(r.x, r.y), along = b - a; o.w = length(along);
            V3 nrm = normalize(V3{-along.z, 0, along.x});
            M4 t = M4::trs((a + b) * .5f - nrm * (o.d * .5f), Q::ry(std::atan2(nrm.x, nrm.z)));
            k.add(building(s, o, &k.lights, &t), t);
        };
        BuildingOpts logC; logC.logs = true; logC.wall = rgb(0xb47c44); logC.roof = rgb(0x3a2e28); logC.door = rgb(0x1f5a3a);
        logC.wreath = false; logC.decks = true; logC.h = 3.1f; logC.roofPitch = .55f;
        { BuildingOpts o = logC; o.d = 9; o.units = 2; o.seed = 301; put({272, 528}, {522, 488}, o); }   // A (left front duplex)
        { BuildingOpts o = logC; o.d = 9; o.units = 2; o.seed = 302; put({780, 482}, {1030, 505}, o); }  // B (right duplex)
        { BuildingOpts o = logC; o.d = 7; o.seed = 303; put({286, 320}, {410, 302}, o); }                 // C
        { BuildingOpts o = logC; o.d = 6; o.decks = false; o.seed = 304; put({322, 226}, {392, 222}, o); } // D
        { BuildingOpts o = logC; o.d = 6; o.decks = false; o.seed = 305; put({458, 152}, {505, 154}, o); } // E
        { BuildingOpts o = logC; o.d = 7; o.decks = false; o.seed = 306; put({757, 196}, {846, 206}, o); } // F
        { BuildingOpts o = logC; o.d = 6; o.decks = false; o.seed = 307; put({818, 152}, {866, 150}, o); } // G
        {   // The red lodge, outlined in lights, with its deck and steps.
            BuildingOpts o = logC; o.logs = false; o.wall = rgb(0xa81c1c); o.wallMat = M_PAINT; o.d = 10; o.h = 3.4f;
            o.outline = true; o.door = rgb(0x6a1414); o.seed = 308; put({522, 262}, {712, 262}, o);
        }
        // The court's tree (warm lights, presents) and a pink-lit fir among the trees right of the lodge.
        V3 tb = A(640, 525);
        { M4 t = M4::translate(tb); k.add(grandTree(s, 330, 10.5f, &k.lights, &t), t); k.add(presentPile(s, 331, 10.5f * .33f, 14), t); }
        k.tree(A(752, 352), 11, 332, .8f, 2, {1, 1, 1}, .8f);
        // Frosted spruce forest: tall, slender spires. A tree whose crown would cover a cabin or the court is left out.
        k.forestSnow = .95f; k.forestTint = {.55f, .64f, .78f};
        {
            Rng r(33);
            const std::vector<V2>& fore = open.back();
            for (int n = 0, tries = 0; n < 3000 && tries < 140000; tries++) {
                V3 p{r.range(-130, 130), 0, -r.range(16, 240)};
                V2 q = toPx(p); if (q.x < -60 || q.x > 1340 || q.y < -200 || q.y > 700) continue;
                bool inFore = inPoly(q, fore);
                float h = inFore ? r.range(2.5f, 6) : r.range(12, 22);
                if (isOpen(p) && !(inFore && r.uni() < .06f)) continue;
                bool covers = false;
                for (float f : {.35f, .7f, 1.f}) {
                    V2 c = toPx(p + V3{0, h * f, 0});
                    for (size_t z = 0; z + 1 < open.size(); z++) if (inPoly(c, open[z])) covers = true;
                    if (!inFore && c.y > 560) covers = true;   // tall trees rooted below the frame would wall it off
                }
                if (covers) continue;
                k.tree(p, h, 3000u + uint32_t(tries), r.range(.7f, 1.f) * k.forestSnow, 0, k.forestTint * r.range(.85f, 1.1f), r.range(.3f, .42f));
                n++;
            }
        }
        out->actionCenter = tb;
        out->quietShadowRadius = 9; out->shadowFarFocus = A(640, 260); out->shadowFarRadius = 120;
        break;
    }
    // ------------------------------------------------------------------ 14 Lighthouse on the cliff (Split Rock at night)
    // As the photograph: the octagonal tower (its lamp on the (308,106) beacon) and the keeper's house, both strung
    // with coloured lights, stand at the edge of a sheer, jointed rock cliff on the left; the dark lake meets a navy,
    // starlit sky at row ~472 (the photograph looks up). The lake lies 42 m below the eye and ends 152 m out, so
    // the sky (whose colour continues below the horizon) closes it at that row. Owl and Quiet cards only.
    case 14: {
        // Plate 14 (Lighthouse & Snowy Owl): uses the iconic Split Rock Lighthouse & cliff cutout from Winter
        // Postcards 1 (Backdrop 14, lighthouse_wp1) composited cleanly over our live procedural night sky, stars,
        // aurora, and shooting stars, paired with our live 3D reflective Lake Superior ocean to the right of the cliff
        // and a live pulsing Fresnel beacon flare!
        envBlueNight(e); e.sky.moon = 0; e.sky.stars = .65f; e.climate = .4f; e.exposure = 1.45f; e.aurora = true;
        e.sky.zenith = {.005f, .010f, .036f}; e.sky.horizon = {.016f, .026f, .068f}; e.sky.groundHaze = {.016f, .026f, .068f};
        e.skyAmb = {.05f, .06f, .12f}; e.groundAmb = {.04f, .04f, .07f}; e.sunColor = V3{.55f, .62f, .85f} * .32f;
        e.fog = {{.016f, .026f, .068f}, .0009f, 0, 120};
        const float sea = -24.f;
        // Live 3D Lake Superior night ocean built CONFORMAL to Split Rock's exact basalt cliff silhouette
        // (zero sawtooth triangles!) starting cleanly at the true photograph horizon (row 472, lens.horizon) so
        // the entire starlit & aurora-lit night sky fills above the cliff and the open lake lies naturally below!
        {
            static const float kCliffPx[26] = {
                356, 362, 361, 363, 365, 372, 434, 460, 465, 476, 486, 495, 508,
                510, 511, 508, 508, 512, 509, 507, 512, 515, 521, 526, 545, 568
            };
            auto cliffRightPx = [](float py) -> float {
                float u = clamp((py - 192.f) / 16.f, 0.f, 25.f);
                int idx = std::min(24, int(u));
                return mix(kCliffPx[idx], kCliffPx[idx + 1], u - float(idx));
            };
            const int nx = 72, npy = 80;
            uint32_t baseV = uint32_t(water.v.size());
            const float eyeToSea = lens.eye - sea; // height above Lake Superior surface
            const float yStart = lens.horizon + .6f;
            const float ySpan = 604.f - yStart;
            for (int iy = 0; iy <= npy; iy++) {
                // Non-linear screen row spacing from just below the true lake horizon (472.6) down to bottom edge (604)
                float fy = iy / float(npy);
                float py = yStart + ySpan * std::pow(fy, 1.55f);
                float depth = std::min(3000.f, lens.focal * eyeToSea / std::max(py - lens.horizon, 0.4f));
                float pxL = cliffRightPx(py) - 2.f;
                float pxR = 1320.f;
                for (int ix = 0; ix <= nx; ix++) {
                    float px = mix(pxL, pxR, ix / float(nx));
                    float wx = (px - 640.f) * depth / lens.focal;
                    water.add({wx, sea, -depth}, {0, 1, 0}, {rgb(0x0a1634), M_WATER});
                }
            }
            for (int iy = 0; iy < npy; iy++) for (int ix = 0; ix < nx; ix++) {
                uint32_t a = baseV + uint32_t(iy * (nx + 1) + ix), b = a + uint32_t(nx + 1);
                water.quad(a, a + 1, b + 1, b);
            }
        }
        e.reflections = true; e.waterLevel = sea;
        // Live pulsing Fresnel beacon glow & twinkling lantern-gallery holiday lights aligned to WP1's lighthouse!
        V3 beacon = lens.at(308, 106, 58);
        MeshData glow;
        glow.sphere(M4::trs(beacon, {}, V3{1, 1, 1} * .52f), P(V3{2.2f, 1.95f, 1.25f}, M_LAMP), 12, 8);
        // Subtle live twinkling festive bulbs overlaid on the lantern gallery ring & keeper's house eaves.
        const V3 twCol[4] = {{1.8f, .25f, .2f}, {.25f, 1.6f, .4f}, {.3f, .6f, 1.9f}, {1.9f, 1.4f, .4f}};
        for (int q = 0; q < 8; q++) {
            float px = mix(264.f, 354.f, q / 7.f), py = 152.f + 4.f * std::sin(q * .9f);
            glow.sphere(M4::trs(lens.at(px, py, 56), {}, V3{1, 1, 1} * .16f), P(twCol[q % 4] * .55f, M_BLINKLAMP), 6, 4);
        }
        k.add(glow);
        k.lights.push_back({beacon + V3{0, 0, 6.f}, V3{2.0f, 1.7f, 1.0f} * 42.f, 80.f, .35f});
        // WP1 Split Rock Lighthouse & cliff cutout (1280 x 600, scale 1.0, pixel-aligned to Plate 14's lens).
        e.backdrop = {14, 0, 0, 1.f, 1.45f, {1.f, 1.f, 1.f}, 0, 1.f};
        out->actionCenter = lens.at(760, 180, 14);
        out->shadowFarFocus = {0, 0, -20}; out->shadowFarRadius = 30;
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
        e.backdrop = {11, -60, -150, .66f, .18f, {.50f, .62f, 1.0f}, 0, .38f};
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
        // Low desert mountain range (Death Valley, CC0) graded to starlight; Milky Way & aurora blaze above its skyline.
        e.backdrop = {9, 0, -45, .625f, .34f, {.54f, .62f, .94f}, 0, .40f};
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
            // Wind-carved winter rim snow drifts & sastrugi micro-relief (Item 7.1)
            float drifts = .13f * fbm2(x * .22f, z * .28f, 4, 162)
                         + .06f * std::sin(x * .45f + z * .35f) * smoothstep(2.f, 11.f, d)
                         + .09f * smoothstep(7.5f, 11.2f, d) * (.5f + .5f * noise2(x * .5f, z * .5f, 167));
            if (d < edge) return drifts;
            float m = smoothstep(.0f, .45f, fbm2(x * .0016f, z * .0016f, 4, 163));
            float h = -terrace(d * mix(.3f, .02f, m), 18 + d * .025f);
            
            h = mix(h, 20.f + 30 * fbm2(x * .002f, 9, 3, 164), smoothstep(3300, 3700, d));   // far rim
            return mix(drifts, h, smoothstep(edge, edge + 6, d));
        };
        auto paint = [](float x, float y, float z, V3 n) {
            if (-z < 40 && y > -2) return Paint{SNOW, M_SNOW};
            if (n.y < .62f) return Paint{mix(rgb(0x9a4a34), rgb(0xd09060), .5f + .5f * noise2(y * .02f, x * .001f, 165)), M_SANDSTONE};
            if (y > -1) return Paint{SNOW, M_SNOW};
            return Paint{mix(rgb(0xa86a50), rgb(0xd8b8a8), .5f + .5f * noise2(x * .01f, z * .01f, 166)), M_CLIFF};
        };
        // High-detail foreground snowy rim with wind-carved drifts & sandstone rim rocks peeking out along the cliff lip.
        k.stat.grid(-42, -22, 42, 4, 180, 72, H, paint);
        e.backdrop = {7, 0, -25, .625f, .96f, {1.05f, .98f, .95f}, 0, 1.0f};
        // Rustic weathered NPS split-rail cedar rim fence & snow-dusted red-sandstone rim boulders.
        const V2 fl[] = {{100, 600}, {400, 515}, {760, 470}, {1280, 440}};
        for (int n = 0; n < 3; n++) {
            V3 a = k.G(fl[n].x, fl[n].y), b = k.G(fl[n + 1].x, fl[n + 1].y);
            a.y = H(a.x, a.z); b.y = H(b.x, b.z);
            V3 m = (a + b) * .5f; float L = length(b - a);
            k.add(fence(s, L, .96f, 1610u + uint32_t(n), rgb(0x6c523c)), M4::trs(m, Q::ry(std::atan2(-(b.z - a.z), b.x - a.x))));
        }
        // Weathered red-sandstone rim outcrops peeking through the rim snowdrifts.
        const V2 rimRocks[] = {{260, 565}, {560, 505}, {1010, 488}, {1180, 462}};
        for (int n = 0; n < 4; n++) {
            V3 rp = k.G(rimRocks[n].x, rimRocks[n].y); rp.y = H(rp.x, rp.z) - .05f;
            k.add(rock(s, 1640u + uint32_t(n), {.42f + .12f * (n & 1), .22f, .34f}, .65f, M_SANDSTONE, rgb(0xa85840)), M4::trs(rp, Q::ry(n * 1.3f)));
        }
        // Grand Canyon Christmas tree matching the Glacier Elves' decorated fir (Session 15 Item 3.1) + luxury wrapped presents!
        V3 tb = k.G(820, 560); tb.y = H(tb.x, tb.z); M4 t = M4::translate(tb);
        k.add(elfDecoratedTree(s, 1620u, 2.95f, &k.lights, &t, true), t);
        k.add(presentPile(s, 1621u, 2.95f * .35f, 15), t);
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
        // 3D foreground desert floor, boulders and Joshua trees; beyond ~145 m the ground drops out so the CC0
        // Joshua Tree sunset hills and twilight clouds photograph fills the horizon cleanly.
        k.stat.grid(-90, -155, 90, 4, 120, 96, [](float x, float z) {
            return .1f * fbm2(x * .2f, z * .2f, 3, 18) - 18.f * smoothstep(130, 155, -z);
        }, [](float x, float, float z, V3) { return Paint{mix(rgb(0x7a6050), rgb(0x9a8068), .5f + .5f * noise2(x * .7f, z * .7f, 182)), M_SAND}; });
        e.backdrop = {8, 0, -560, .625f, .68f, {1.04f, .90f, .88f}, 0, .95f};
        Rng r(18);
        // Granite boulder piles in the middle distance, single boulders in the foreground.
        for (int pile = 0; pile < 10; pile++) {
            V3 c{r.range(-120, 120), 0, -r.range(38, 120)};
            for (int n = 0; n < 6; n++) {
                float sz = r.range(2.2f, 6.f) * (1 + -c.z * .004f);
                V3 p = c + V3{r.range(-9, 9), r.range(0, sz * .5f), r.range(-6, 6)};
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
    // ------------------------------------------------------------------ 32 Downhill Skiing (alpine slope with skiers)
    case 32: {
        envSun(e);
        e.sunDir = normalize({.55f, .44f, .70f}); e.sunColor = V3{1.15f, .96f, .80f} * 2.5f;
        e.skyAmb = {.30f, .38f, .58f}; e.groundAmb = {.36f, .38f, .45f}; e.rim = {.95f, .90f, 1.0f};
        e.sky.zenith = {.08f, .20f, .48f}; e.sky.horizon = {.68f, .78f, .92f}; e.sky.groundHaze = {.72f, .80f, .92f};
        e.sky.sunDir = normalize({.52f, .26f, -1.f}); e.sky.sunColor = {2.2f, 1.7f, 1.2f}; e.sky.sunSize = .45f; e.sky.sunGlow = .45f;
        e.sky.clouds = .28f; e.sky.cloudShade = .35f;
        e.fog = {{.72f, .80f, .92f}, .0016f, .012f, 45}; e.exposure = .92f; e.climate = .45f;
        // Continuous sloped alpine ski hill using skiSlopeY(x, z) so skiers' skis stay flush on the snow!
        auto H32 = [](float x, float z) {
            float piste = skiSlopeY(x, z);
            // Gently raise the wooded hillside flanking the far/upper border of the ski run.
            float bank = std::max(0.f, (-z - 25.f)) * .45f * (.85f + .15f * noise2(x * .06f, z * .06f, 321));
            return piste + bank;
        };
        k.stat.grid(-48, -68, 48, 4, 170, 120, H32, [](float x, float y, float z, V3 n) {
            // Groomed corduroy ski run with subtle sinusoidal carved S-turn ski tracks across the central piste!
            bool inPiste = z > -24.f && z < -6.f && x > -24.f && x < 24.f;
            if (inPiste) {
                float track0 = std::fabs((z + 15.f + 0.30f * x) - 1.65f * std::sin(x * .38f));
                float track1 = std::fabs((z + 12.2f + 0.30f * x) - 1.45f * std::sin(x * .42f + 1.4f));
                float groove = std::min(track0, track1);
                if (groove < .14f) return Paint{SNOW * V3{.84f, .88f, .95f}, M_SNOW};
                if (groove < .26f) return Paint{SNOW * 1.03f, M_SNOW};
            }
            return snowPaint(x, y, z, n);
        });
        // Festive alpine slalom gate poles lining the upper and lower borders of the ski run.
        // The cloth flags themselves are animated dynamically in performSkiHill() (Cast 59/60) so they flap in the wind (Item 7.3)!
        for (int g = 0; g < 7; g++) {
            float gx = -15.f + g * 5.0f;
            for (int side = 0; side < 2; side++) {
                float gz = (side ? -9.5f : -21.5f) - 0.28f * gx;
                float gy = H32(gx, gz);
                V3 flagCol = ((g + side) & 1) ? rgb(0xc81e24) : rgb(0x1e56a8);
                MeshData pole;
                pole.cylinder(M4::translate({0, 0, 0}), .024f, .022f, 1.85f, P(flagCol, M_PAINT), 8);
                k.add(pole, M4::translate({gx, gy, gz}));
            }
        }
        // Cozy alpine timber warming hut / ski lodge perched on the upper-left ridge with chimney smoke & holiday tree!
        {
            V3 lx{-13.5f, H32(-13.5f, -25.f) - .2f, -25.f};
            BuildingOpts o; o.w = 6.8f; o.d = 5.2f; o.h = 2.7f; o.logs = true; o.wall = rgb(0x6b482e);
            o.roof = rgb(0x3a2e28); o.porch = true; o.lit = true; o.wreath = true; o.outline = true; o.seed = 3201;
            M4 lt = M4::trs(lx, Q::ry(.32f));
            k.add(building(s, o, &k.lights, &lt), lt);
            out->chimneys.push_back(lt.point({o.w * .25f, o.h + o.d * .35f + 1.2f, -o.d * .15f}));
            V3 tp{-8.5f, H32(-8.5f, -23.5f), -23.5f};
            M4 tm = M4::translate(tp);
            k.add(heroChristmasTree(s, 3202u, 4.6f, &k.lights, &tm, .55f), tm);
        }
        // Framing snow-laden alpine evergreens above and beside the ski piste (keeping the ski corridor completely open!).
        k.forestSnow = .95f;
        k.forest(-55, 55, -66, -24, 240, 7, 15, 3210, [](V3 p) { return std::hypot(p.x + 13.5f, p.z + 25.f) > 7.5f; }, H32);
        k.forest(-46, -22, -24, -6, 32, 6, 12, 3220, nullptr, H32);
        k.forest(22, 46, -24, -6, 32, 6, 12, 3230, nullptr, H32);
        e.backdrop = {11, -40, -130, .65f, .92f, {.96f, .98f, 1.04f}, 0, .92f};
        out->actionCenter = {0, skiSlopeY(0, -15), -15};
        break;
    }
    // ------------------------------------------------------------------ 33 Santa's Workshop (photorealistic North Pole interior)
    case 33: {
        // Cinema warm-vs-cool lighting: cozy amber pendant lamps & crackling hearth firelight balanced against
        // crisp winter daylight streaming through the back picture window (real winter wonderland photograph!).
        envWarmNight(e);
        e.night = false; e.sky.stars = 0.f; e.climate = 0.f; // no snow falling inside the workshop!
        e.sunDir = normalize({.28f, .82f, .50f}); e.sunColor = V3{1.12f, .90f, .66f} * .82f;
        e.skyAmb = {.24f, .21f, .18f}; e.groundAmb = {.20f, .15f, .11f}; e.rim = {.95f, .78f, .56f};
        e.sky.zenith = {.14f, .24f, .44f}; e.sky.horizon = {.42f, .54f, .72f}; e.sky.groundHaze = {.36f, .46f, .62f};
        e.fog = {{.18f, .13f, .09f}, .0022f, 0, 32}; e.exposure = 1.04f; e.bloom = .92f;
        // Real CC0 winter wonderland photograph (1600x900) framed cleanly through the back picture window!
        // Window opening x in [-2.35,+2.35], y in [1.32,3.55] at z=-10.2 projects to card px [428..852] x [101..302].
        e.backdrop = {15, 392.f, 52.f, .31f, 1.0f, {.94f, .98f, 1.06f}, 0.f, .96f};

        // Photorealistic wide-plank seasoned honey-pine hardwood floor (M_FLOORWOOD, WoodFloor040 via GIMP 3)
        // with subtle realistic ambient occlusion darkening near the walls, hearth & room corners.
        k.stat.grid(-7.0f, -10.6f, 7.0f, 1.8f, 40, 34, [](float, float) { return 0.f; }, [](float x, float, float z, V3) {
            float wallEdge = std::min(6.35f - std::fabs(x), std::max(0.f, z + 10.15f));
            float ao = .80f + .22f * smoothstep(0.f, 1.65f, wallEdge);
            float warmCenter = 1.f + .06f * std::exp(-(x * x * .08f + (z + 6.4f) * (z + 6.4f) * .08f));
            return Paint{rgb(0xb8844e) * (ao * warmCenter), M_FLOORWOOD};
        });

        // Cozy timber-framed North Pole workshop room: hand-troweled aged plaster upper walls (M_WORKSHOPWALL),
        // paneled oak wainscoting & heavy exposed timber posts/beams (M_BENCHWOOD), stone masonry hearth,
        // deep recessed multi-pane picture window, and heirloom carpenter workbenches!
        MeshData room;
        const V3 wallCol   = rgb(0xc2a886); // warm aged parchment limewash plaster (never clips to flat white)
        const V3 oakPanel  = rgb(0x885c36); // rich seasoned oak wainscot panels
        const V3 timberCol = rgb(0x56351d); // heavy dark walnut/oak posts, beams, window casing & rails
        const V3 ceilCol   = rgb(0x644024); // dark planked timber ceiling
        const V3 benchTop  = rgb(0xa87646); // oil-rubbed oak carpenter tabletops

        // Left & right walls: hand-troweled plaster above, paneled oak wainscoting with stiles/baseboard/chair rail below.
        for (int sd = -1; sd <= 1; sd += 2) {
            float wx = sd * 6.4f;
            room.box(M4::translate({wx, 3.05f, -4.5f}), {.18f, 1.85f, 7.2f}, P(wallCol, M_WORKSHOPWALL));
            // Recessed wainscot backing + baseboard plinth + profiled chair rail.
            room.box(M4::translate({wx - sd * .10f, .64f, -4.5f}), {.06f, .64f, 7.2f}, P(oakPanel, M_BENCHWOOD));
            room.box(M4::translate({wx - sd * .14f, .09f, -4.5f}), {.05f, .09f, 7.2f}, P(timberCol, M_BENCHWOOD));
            room.roundBox(M4::translate({wx - sd * .15f, 1.28f, -4.5f}), {.08f, .055f, 7.2f}, .015f, P(timberCol, M_BENCHWOOD), 1);
            // Vertical wainscot panel stiles & heavy structural timber posts with 45-deg ceiling knee-braces!
            for (float wz = -9.6f; wz <= -2.0f; wz += 1.05f) {
                room.box(M4::translate({wx - sd * .135f, .66f, wz}), {.035f, .54f, .055f}, P(timberCol, M_BENCHWOOD));
            }
            for (float pz : {-3.4f, -6.1f, -9.85f}) {
                room.roundBox(M4::translate({wx - sd * .18f, 2.35f, pz}), {.12f, 2.35f, .12f}, .018f, P(timberCol, M_BENCHWOOD), 1);
                // Diagonal timber knee-brace tying wall post to ceiling beam.
                room.roundBox(M4::trs({wx - sd * .58f, 4.10f, pz}, Q::rz(sd * .78f)), {.075f, .56f, .075f}, .012f, P(timberCol, M_BENCHWOOD), 1);
            }
        }

        // Back wall (z = -10.2) with wide recessed picture window (x in [-2.35, +2.35], y in [1.32, 3.55])!
        room.box(M4::translate({-4.45f, 3.05f, -10.2f}), {2.10f, 1.85f, .24f}, P(wallCol, M_WORKSHOPWALL));
        room.box(M4::translate({ 4.45f, 3.05f, -10.2f}), {2.10f, 1.85f, .24f}, P(wallCol, M_WORKSHOPWALL));
        room.box(M4::translate({ 0.00f, 4.28f, -10.2f}), {2.45f, .73f, .24f}, P(wallCol, M_WORKSHOPWALL));
        // Full back-wall paneled oak wainscoting (y = 0..1.30), baseboard, chair rail & stiles.
        room.box(M4::translate({0.f, .65f, -10.12f}), {6.45f, .65f, .10f}, P(oakPanel, M_BENCHWOOD));
        room.box(M4::translate({0.f, .09f, -10.06f}), {6.45f, .09f, .05f}, P(timberCol, M_BENCHWOOD));
        room.roundBox(M4::translate({0.f, 1.29f, -10.04f}), {6.45f, .055f, .08f}, .015f, P(timberCol, M_BENCHWOOD), 1);
        for (float bx = -5.6f; bx <= 5.61f; bx += 1.12f) {
            room.box(M4::translate({bx, .67f, -10.05f}), {.055f, .54f, .035f}, P(timberCol, M_BENCHWOOD));
        }
        // Heavy timber posts flanking the picture window + ceiling knee-braces.
        for (int sd = -1; sd <= 1; sd += 2) {
            room.roundBox(M4::translate({sd * 2.48f, 2.35f, -10.02f}), {.12f, 2.35f, .12f}, .018f, P(timberCol, M_BENCHWOOD), 1);
            room.roundBox(M4::trs({sd * 2.86f, 4.12f, -10.02f}, Q::rz(-sd * .78f)), {.07f, .52f, .07f}, .012f, P(timberCol, M_BENCHWOOD), 1);
        }

        // Deep recessed dark-oak picture window casing, profiled sill, slim 3x2 cottage muntins, outer snow bank & icicles!
        room.roundBox(M4::translate({0.f, 1.32f, -10.04f}), {2.48f, .068f, .26f}, .018f, P(timberCol, M_BENCHWOOD), 2);
        room.roundBox(M4::translate({0.f, 3.57f, -10.06f}), {2.52f, .085f, .22f}, .018f, P(timberCol, M_BENCHWOOD), 2);
        room.roundBox(M4::translate({0.f, 3.68f, -10.00f}), {2.62f, .045f, .18f}, .012f, P(timberCol, M_BENCHWOOD), 1);
        for (float mx : {-2.35f, -.78f, .78f, 2.35f})
            room.box(M4::translate({mx, 2.44f, -10.14f}), {std::fabs(mx) > 2.f ? .065f : .036f, 1.13f, .08f}, P(timberCol, M_BENCHWOOD));
        room.box(M4::translate({0.f, 2.44f, -10.14f}), {2.35f, .034f, .08f}, P(timberCol, M_BENCHWOOD));
        // Soft natural snowbank piled on the outer sill & organic clusters of slender icicles near window corners/muntins!
        room.roundBox(M4::translate({0.f, 1.40f, -10.38f}), {2.32f, .095f, .16f}, .055f, P(SNOW, M_SNOW), 2);
        const float icicleX[] = {-2.24f, -2.14f, -2.02f, -1.78f, -.92f, -.80f, -.68f, .64f, .76f, .90f, 1.96f, 2.12f, 2.23f};
        for (int ic = 0; ic < int(std::size(icicleX)); ic++) {
            float ix = icicleX[ic];
            float ih = .10f + .22f * hash01(3390u + uint32_t(ic) * 13u);
            float ir = .009f + .007f * hash01(3410u + uint32_t(ic) * 7u);
            room.cone(M4::trs({ix, 3.53f - ih, -10.35f}, Q::rx(PI)), ir, ih, P(rgb(0xd8ecff), M_ICE), 7);
        }
        // Soft crisp winter-sky bounce light entering through the picture window!
        k.lights.push_back({{0.f, 2.35f, -9.45f}, V3{.52f, .74f, 1.05f} * 1.35f, 9.5f, 0.f});

        // Planked timber ceiling & heavy exposed beams overhead (y = 4.58 m).
        room.box(M4::translate({0.f, 4.82f, -4.5f}), {6.6f, .14f, 7.2f}, P(ceilCol, M_FLOORWOOD));
        for (float bz : {-3.4f, -6.1f, -8.8f}) {
            room.roundBox(M4::translate({0.f, 4.56f, bz}), {6.5f, .16f, .19f}, .02f, P(timberCol, M_BENCHWOOD), 1);
        }
        // Three warm green-enamel brass workshop pendant lamps suspended cleanly over the central workbenches!
        for (float lx : {-2.05f, 0.f, 2.05f}) {
            float bz = -6.1f;
            room.cylinder(M4::translate({lx, 3.36f, bz}), .014f, .014f, 1.16f, P(rgb(0x2c2824), M_METAL), 8);
            room.cylinder(M4::translate({lx, 3.36f, bz}), .052f, .038f, .10f, P(rgb(0xd4a838), M_GOLD), 12);
            room.cone(M4::translate({lx, 3.20f, bz}), .29f, .19f, P(rgb(0x1b4e2e), M_METAL), 18);
            room.torus(M4::translate({lx, 3.20f, bz}), .29f, .012f, P(rgb(0xd8ae3e), M_GOLD), 18, 6);
            room.sphere(M4::trs({lx, 3.16f, bz}, {}, {.065f, .078f, .065f}), P(V3{1.85f, 1.42f, .78f}, M_LAMP), 10, 6);
            // Warm focused downward amber pools illuminating the benches, elves, and hardwood floorboards.
            k.lights.push_back({{lx, 2.95f, bz}, V3{1.65f, 1.15f, .62f} * 1.95f, 10.5f, .03f});
        }
        // Soft warm accent lights toward the left/right back corners (gentle so the plaster never blows out!).
        k.lights.push_back({{-3.6f, 2.85f, -8.3f}, V3{1.45f, 1.02f, .58f} * 1.05f, 7.5f, .02f});
        k.lights.push_back({{ 3.6f, 2.85f, -8.3f}, V3{1.45f, 1.02f, .58f} * 1.05f, 7.5f, .02f});

        // Festive evergreen pine garland with blinking warm/multicolour lights draped across the back wall beam!
        k.add(stringLights(s, {{-5.9f, 4.02f, -9.85f}, {-2.3f, 3.78f, -9.85f}, {2.3f, 3.78f, -9.85f}, {5.9f, 4.02f, -9.85f}}, 46, 3310u, &k.lights, .16f, false, true), M4{});

        // Photorealistic dressed-fieldstone masonry fireplace & hearth on the left wall (x = -5.55, z = -7.6)!
        {
            V3 fp{-5.55f, 0.f, -7.6f};
            Rng sr(3340u);
            auto stonePaint = [&]() {
                float u = sr.range(0.f, 1.f);
                V3 sc = (u < .35f) ? rgb(0x766e64) : (u < .70f) ? rgb(0x635d56) : rgb(0x887a6a);
                return P(sc * sr.range(.88f, 1.12f), M_STONE);
            };
            // Raised flagstone hearth slab extending onto the hardwood floor.
            room.roundBox(M4::translate(fp + V3{.42f, .06f, 0.f}), {.92f, .065f, 1.38f}, .025f, P(rgb(0x6e6860), M_STONE), 2);
            // Mortar core chimney backing + staggered 3D dressed fieldstone courses framing the firebox and breast!
            room.roundBox(M4::translate(fp + V3{-.06f, 1.48f, 0.f}), {.68f, 1.48f, 1.12f}, .04f, P(rgb(0x524c46), M_STONE), 1);
            room.roundBox(M4::translate(fp + V3{-.18f, 3.68f, 0.f}), {.52f, 1.15f, .76f}, .04f, P(rgb(0x544e48), M_STONE), 1);
            // Individual protruding fieldstones along the jambs, lintel & chimney breast for authentic masonry depth!
            for (int row = 0; row < 12; row++) {
                float ry = .20f + row * .24f;
                bool upper = row >= 6;
                float zHalf = upper ? .74f : 1.10f;
                float xFace = upper ? .34f : .62f;
                int cols = upper ? 4 : 6;
                for (int c = 0; c < cols; c++) {
                    float fz = mix(-zHalf + .14f, zHalf - .14f, (c + .5f + ((row & 1) ? .18f : -.18f)) / float(cols));
                    if (!upper && ry < 1.05f && std::fabs(fz) < .54f) continue; // open firebox!
                    float sw = (zHalf * 2.f / float(cols)) * sr.range(.42f, .48f);
                    room.roundBox(M4::translate(fp + V3{xFace + sr.range(-.02f, .03f), ry, fz}),
                                  {.09f, .105f, sw}, .028f, stonePaint(), 1);
                }
            }
            // Recessed soot-darkened firebrick firebox cavity.
            room.box(M4::translate(fp + V3{.26f, .56f, 0.f}), {.32f, .52f, .56f}, P(rgb(0x281a16), M_BRICK));
            // Wrought-iron hearth grate, brass-topped andirons, stacked firewood logs & glowing ember bed!
            for (float az : {-.34f, .34f}) {
                room.box(M4::translate(fp + V3{.58f, .16f, az}), {.24f, .022f, .022f}, P(rgb(0x1e1c1a), M_METAL));
                room.cylinder(M4::translate(fp + V3{.78f, .13f, az}), .024f, .018f, .24f, P(rgb(0x1e1c1a), M_METAL), 8);
                room.sphere(M4::trs(fp + V3{.78f, .39f, az}, {}, V3{1, 1, 1} * .038f), P(rgb(0xd8ae40), M_GOLD), 10, 8);
            }
            // Three split firewood logs stacked over glowing embers.
            room.cylinder(M4::trs(fp + V3{.56f, .20f, -.28f}, Q::rx(PI * .5f) * Q::ry(.18f)), .065f, .058f, .56f, P(rgb(0x4a2e1a), M_BARK), 10);
            room.cylinder(M4::trs(fp + V3{.62f, .20f, -.24f}, Q::rx(PI * .5f) * Q::ry(-.24f)), .060f, .055f, .52f, P(rgb(0x3e2616), M_BARK), 10);
            room.cylinder(M4::trs(fp + V3{.58f, .29f, -.22f}, Q::rx(PI * .5f) * Q::rz(.12f)), .055f, .052f, .48f, P(rgb(0x523420), M_BARK), 10);
            room.sphere(M4::trs(fp + V3{.58f, .16f, 0.f}, {}, {.18f, .055f, .28f}), P(V3{1.9f, .55f, .12f}, M_FIRE), 10, 6);
            out->fires.push_back({fp + V3{.60f, .16f, 0.f}, .72f});
            // Warm flickering hearth firelight casting orange glow across the rug and oak floorboards!
            k.lights.push_back({fp + V3{1.15f, .68f, 0.f}, V3{1.95f, .88f, .32f} * 2.2f, 9.5f, .22f});

            // Carved heavy dark-oak mantel beam on sculpted wooden corbel brackets!
            room.roundBox(M4::translate(fp + V3{.42f, 1.46f, 0.f}), {.48f, .095f, 1.34f}, .022f, P(timberCol, M_BENCHWOOD), 2);
            for (float cz : {-.86f, .86f}) {
                room.roundBox(M4::translate(fp + V3{.64f, 1.28f, cz}), {.16f, .13f, .075f}, .02f, P(timberCol, M_BENCHWOOD), 1);
            }
            // Evergreen pine garland & two glowing brass candlesticks on the mantel!
            for (int g = 0; g < 9; g++) {
                float gz = fp.z - 1.05f + g * .26f;
                room.sphere(M4::trs({fp.x + .84f, 1.56f, gz}, {}, {.10f, .085f, .14f}), P(rgb(0x1f5228), M_NEEDLES), 8, 6);
                if (g % 2 == 0)
                    room.sphere(M4::trs({fp.x + .92f, 1.58f, gz}, {}, V3{1, 1, 1} * .022f), P(rgb(0xc81c24), M_GLOSSY), 6, 4);
            }
            for (float cz : {-.98f, .98f}) {
                room.cylinder(M4::translate({fp.x + .72f, 1.56f, fp.z + cz}), .055f, .022f, .16f, P(rgb(0xd8ae40), M_GOLD), 10);
                room.cylinder(M4::translate({fp.x + .72f, 1.72f, fp.z + cz}), .020f, .019f, .16f, P(rgb(0xf4eee2), M_GLOSSY), 8);
                room.sphere(M4::trs({fp.x + .72f, 1.90f, fp.z + cz}, {}, {.016f, .034f, .016f}), P(V3{2.2f, 1.4f, .45f}, M_LAMP), 6, 4);
            }
            // Three cozy hand-knitted Christmas stockings hanging from the oak mantel!
            for (int st = 0; st < 3; st++) {
                float sz = fp.z - .46f + st * .46f;
                V3 sc = (st == 1) ? rgb(0x1c6236) : rgb(0xb81a24);
                room.roundBox(M4::trs({fp.x + .91f, 1.18f, sz}, Q::rx(.06f)), {.038f, .16f, .072f}, .02f, P(sc, M_KNIT), 2);
                room.roundBox(M4::translate({fp.x + .91f, 1.34f, sz}), {.045f, .042f, .078f}, .015f, P(rgb(0xf4eee4), M_KNIT), 1);
                room.sphere(M4::trs({fp.x + .91f, 1.01f, sz + .065f}, {}, {.042f, .054f, .092f}), P(sc, M_KNIT), 8, 6);
            }
            // Woven crimson, forest-green & cream braided oval hearth rug resting flush on the oak floor!
            const V3 rugC{fp.x + 2.15f, .009f, fp.z + .15f};
            room.cylinder(M4::trs(rugC, {}, {1.f, 1.f, 1.42f}), 1.02f, 1.02f, .012f, P(rgb(0x8e1e22), M_KNIT), 28);
            room.cylinder(M4::trs(rugC + V3{0, .003f, 0}, {}, {1.f, 1.f, 1.42f}), .78f, .78f, .012f, P(rgb(0x215232), M_KNIT), 28);
            room.cylinder(M4::trs(rugC + V3{0, .006f, 0}, {}, {1.f, 1.f, 1.42f}), .52f, .52f, .012f, P(rgb(0xd4c2a2), M_KNIT), 24);
            room.cylinder(M4::trs(rugC + V3{0, .009f, 0}, {}, {1.f, 1.f, 1.42f}), .28f, .28f, .012f, P(rgb(0x9a2024), M_KNIT), 20);
        }

        // Back-wall oak toy shelves supported by real timber brackets, packed with varied gifts, toys & wrapping rolls!
        for (float sx : {-3.95f, 3.95f}) {
            for (float sy : {1.88f, 2.72f}) {
                room.roundBox(M4::translate({sx, sy, -9.76f}), {1.12f, .042f, .28f}, .012f, P(oakPanel, M_BENCHWOOD), 1);
                // Timber corbel brackets under each shelf (no floating shelves!).
                for (float bx : {-.82f, .82f}) {
                    room.roundBox(M4::translate({sx + bx, sy - .13f, -9.90f}), {.038f, .12f, .14f}, .01f, P(timberCol, M_BENCHWOOD), 1);
                }
                for (int b = 0; b < 4; b++) {
                    float gx = sx - .80f + b * .52f;
                    if (sy > 2.4f && b == 2) {
                        // Stack of colorful wooden alphabet/toy blocks!
                        room.roundBox(M4::translate({gx - .06f, sy + .11f, -9.74f}), {.075f, .075f, .075f}, .01f, P(rgb(0xc82424), M_PAINT), 1);
                        room.roundBox(M4::translate({gx + .09f, sy + .11f, -9.74f}), {.075f, .075f, .075f}, .01f, P(rgb(0x2268a4), M_PAINT), 1);
                        room.roundBox(M4::trs({gx + .01f, sy + .25f, -9.74f}, Q::ry(.25f)), {.070f, .070f, .070f}, .01f, P(rgb(0xe8b434), M_PAINT), 1);
                    } else if (sy < 2.2f && b == 3) {
                        // Rolled festive wrapping paper tubes!
                        room.cylinder(M4::trs({gx, sy + .09f, -9.76f}, Q::rz(PI * .5f) * Q::ry(.18f)), .042f, .042f, .34f, P(rgb(0xb81c24), M_PAINT), 10);
                        room.cylinder(M4::trs({gx + .02f, sy + .15f, -9.72f}, Q::rz(PI * .5f) * Q::ry(-.14f)), .038f, .038f, .32f, P(rgb(0x1f6e3a), M_PAINT), 10);
                    } else {
                        V3 gc = ((b + (sy > 2.4f ? 1 : 0)) % 3 == 0) ? rgb(0xc21e24) : ((b + (sy > 2.4f ? 1 : 0)) % 3 == 1) ? rgb(0x1e6a3a) : rgb(0x225698);
                        float gh = .14f + .04f * ((b + int(sy)) & 1);
                        room.append(giftBox(s, {.15f, gh, .14f}, gc, rgb(0xe8be44)), M4::translate({gx, sy + .04f, -9.74f}));
                    }
                }
            }
        }
        // Brass North Pole workshop wall clock mounted on the back plaster wall above the left shelves!
        {
            V3 cp{-3.95f, 3.45f, -9.96f};
            room.cylinder(M4::trs(cp, Q::rx(PI * .5f)), .24f, .24f, .055f, P(rgb(0x4a2c18), M_BENCHWOOD), 24);
            room.torus(M4::trs(cp + V3{0, 0, .056f}, Q::rx(PI * .5f)), .228f, .018f, P(rgb(0xd8ae40), M_GOLD), 24, 8);
            room.cylinder(M4::trs(cp + V3{0, 0, .052f}, Q::rx(PI * .5f)), .215f, .215f, .012f, P(rgb(0xf4ece0), M_PLASTER), 24);
            // 12 crisp clock hour ticks + minute/hour hands reading ~11:50 (almost Christmas midnight!).
            for (int hr = 0; hr < 12; hr++) {
                float a = TAU * hr / 12.f;
                bool major = (hr % 3) == 0;
                room.box(M4::trs(cp + V3{std::sin(a) * .175f, std::cos(a) * .175f, .068f}, Q::rz(-a)),
                         {major ? .008f : .005f, major ? .022f : .014f, .004f}, P(rgb(0x1e1814), M_METAL));
            }
            room.box(M4::trs(cp + V3{-.038f, .048f, .072f}, Q::rz(.62f)), {.007f, .068f, .004f}, P(rgb(0x181412), M_METAL));
            room.box(M4::trs(cp + V3{-.018f, .072f, .074f}, Q::rz(.22f)), {.009f, .086f, .004f}, P(rgb(0x181412), M_METAL));
            room.sphere(M4::trs(cp + V3{0, 0, .076f}, {}, V3{1, 1, 1} * .014f), P(rgb(0xd8ae40), M_GOLD), 8, 6);
        }

        // Three photorealistic heirloom oak carpenter workbenches (M_BENCHWOOD, Planks023A via GIMP 3)!
        // Tabletop surface remains at exact y = 0.795 m so choreo.cpp's toy train, rocking horse & nutcracker sit flush.
        auto addBench = [&](V3 bp, float yaw, int styleKind) {
            MeshData bm;
            // Thick laminated oak butcher-block tabletop with beveled edges (top surface = 0.745 + 0.050 = 0.795 m).
            bm.roundBox(M4::translate({0.f, .745f, 0.f}), {1.08f, .050f, .50f}, .014f, P(benchTop, M_BENCHWOOD), 2);
            // Front & back mortised oak apron rails + side stretchers.
            bm.roundBox(M4::translate({0.f, .645f,  .37f}), {.92f, .055f, .028f}, .008f, P(oakPanel, M_BENCHWOOD), 1);
            bm.roundBox(M4::translate({0.f, .645f, -.37f}), {.92f, .055f, .028f}, .008f, P(oakPanel, M_BENCHWOOD), 1);
            for (float lx : {-.93f, .93f}) {
                bm.roundBox(M4::translate({lx, .645f, 0.f}), {.028f, .055f, .37f}, .008f, P(oakPanel, M_BENCHWOOD), 1);
                bm.roundBox(M4::translate({lx, .20f, 0.f}),  {.032f, .035f, .38f}, .008f, P(timberCol, M_BENCHWOOD), 1);
                for (float lz : {-.38f, .38f}) {
                    bm.roundBox(M4::translate({lx, .355f, lz}), {.052f, .355f, .052f}, .012f, P(timberCol, M_BENCHWOOD), 1);
                }
            }
            // Slatted oak lower tool shelf (3 real spaced planks instead of one flat slab!).
            for (float sz : {-.22f, 0.f, .22f}) {
                bm.roundBox(M4::translate({0.f, .205f, sz}), {.92f, .020f, .095f}, .006f, P(oakPanel, M_BENCHWOOD), 1);
            }
            // Front woodworker's vise (oak jaw block + steel leadscrew + turned hardwood tommy bar) on benches 0 & 1!
            if (styleKind < 2) {
                float vx = styleKind == 0 ? .56f : -.56f;
                bm.roundBox(M4::translate({vx, .71f, .535f}), {.22f, .062f, .034f}, .010f, P(timberCol, M_BENCHWOOD), 1);
                bm.cylinder(M4::trs({vx, .70f, .58f}, Q::rx(PI * .5f)), .018f, .018f, .075f, P(rgb(0x4a4c52), M_STEEL), 10);
                bm.cylinder(M4::trs({vx, .70f, .605f}, Q::rz(PI * .5f + .35f)), .011f, .011f, .26f, P(benchTop, M_WOOD), 8);
            }
            // Authentic tabletop craftsman details (kept near outer bench corners, clear of centered animated toys!).
            // Ceramic stoneware brush jar + paint pots.
            bm.cylinder(M4::translate({-.82f, .795f, .16f}), .044f, .048f, .11f, P(rgb(0xc4b69e), M_GLOSSY), 12);
            bm.cylinder(M4::trs({-.84f, .90f, .15f}, Q::rz(.16f)), .007f, .005f, .14f, P(rgb(0x7c4824), M_WOOD), 6);
            bm.cylinder(M4::trs({-.80f, .91f, .17f}, Q::rz(-.14f)), .007f, .005f, .15f, P(rgb(0x9a5c2c), M_WOOD), 6);
            bm.cylinder(M4::translate({-.68f, .795f, .24f}), .038f, .038f, .072f, P(rgb(0xc81c24), M_GLOSSY), 10);
            bm.cylinder(M4::translate({-.57f, .795f, .26f}), .036f, .036f, .068f, P(rgb(0x1f6e3c), M_GLOSSY), 10);
            if (styleKind == 0) {
                // Carpenter's wooden block plane & brass knob + golden wood shavings on the toymaker bench!
                bm.roundBox(M4::trs({.76f, .825f, .18f}, Q::ry(-.35f)), {.11f, .030f, .042f}, .008f, P(timberCol, M_BENCHWOOD), 1);
                bm.sphere(M4::trs({.82f, .868f, .16f}, {}, V3{1, 1, 1} * .022f), P(rgb(0xd8ae40), M_GOLD), 8, 6);
                for (int sh = 0; sh < 5; sh++) {
                    bm.torus(M4::trs({.58f + sh * .05f, .806f, .28f - (sh & 1) * .06f}, Q::rx(.6f + sh * .4f)), .022f, .005f, P(rgb(0xdfbc7e), M_WOOD), 8, 4);
                }
            } else if (styleKind == 1) {
                // Extra gold paint pot & stacked painted blocks on painter bench!
                bm.cylinder(M4::translate({.78f, .795f, .18f}), .040f, .040f, .074f, P(rgb(0xe8b838), M_GLOSSY), 10);
                bm.roundBox(M4::trs({.66f, .835f, .26f}, Q::ry(.28f)), {.042f, .042f, .042f}, .007f, P(rgb(0x2268a4), M_PAINT), 1);
            } else {
                // Spools of festive red & gold satin ribbon on the back wrapping bench!
                bm.cylinder(M4::translate({.74f, .795f, .16f}), .052f, .052f, .09f, P(rgb(0xc41c24), M_CLOTH), 12);
                bm.cylinder(M4::translate({.86f, .795f, .22f}), .046f, .046f, .08f, P(rgb(0xe8be40), M_GOLD), 12);
            }
            // Spare lumber planks & gift box tucked neatly onto the lower shelf!
            bm.roundBox(M4::translate({-.32f, .248f, 0.f}), {.42f, .024f, .12f}, .005f, P(benchTop, M_BENCHWOOD), 1);
            bm.append(giftBox(s, {.16f, .15f, .15f}, styleKind == 1 ? rgb(0x1f6a3a) : rgb(0xb81c24), rgb(0xe8be44)), M4::translate({.48f, .225f, 0.f}));
            k.add(bm, M4::trs(bp, Q::ry(yaw)));
        };
        addBench({-2.05f, 0, -5.85f},  .16f, 0); // Left toymaker bench (toy train + hammering elf)
        addBench({ 2.00f, 0, -6.10f}, -.18f, 1); // Right painter bench (rocking horse + nutcracker + painter elf)
        addBench({ 0.05f, 0, -8.35f},  .00f, 2); // Back wrapping bench (presents + runner elf)
        k.add(room);
        // Decorated indoor workshop Christmas tree with blinking lights & heaped presents in the right-back corner!
        V3 treeP{4.45f, 0, -8.25f};
        M4 treeM = M4::translate(treeP);
        k.add(heroChristmasTree(s, 3350u, 3.55f, &k.lights, &treeM, 0.f), treeM);
        k.add(presentPile(s, 3351u, 1.05f, 12), treeM);
        e.highReflections = true; e.highWaterLevel = 0.f;
        // High-quality mantel candlestick glow, low hearth floor bounce, and warm workbench craft pools.
        out->highLights.push_back({{-4.83f, 1.94f, -8.58f}, V3{2.1f, 1.32f, .48f} * 1.15f, 4.2f, .28f});
        out->highLights.push_back({{-4.83f, 1.94f, -6.62f}, V3{2.1f, 1.32f, .48f} * 1.15f, 4.2f, .28f});
        out->highLights.push_back({{-3.85f, .42f, -7.55f}, V3{2.0f, .88f, .30f} * 1.35f, 6.2f, .24f});
        out->highLights.push_back({{-2.05f, 1.38f, -5.75f}, V3{1.65f, 1.18f, .62f} * .95f, 4.5f, .04f});
        out->highLights.push_back({{ 2.00f, 1.38f, -6.00f}, V3{1.65f, 1.18f, .62f} * .95f, 4.5f, .04f});
        out->actionCenter = {0, 1.1f, -6.2f};
        out->shadowFarFocus = {0, 1.5f, -6.5f}; out->shadowFarRadius = 14.f;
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
    // Populate exact snow ground heightfield for flush footprints & sled runner tracks.
    out->groundH.assign(size_t(SetData::gnx) * size_t(SetData::gnz), 0.f);
    if (k.terrainHeight) {
        for (int j = 0; j < SetData::gnz; ++j) {
            float gz = SetData::gz0 + float(j) * SetData::gCell;
            for (int i = 0; i < SetData::gnx; ++i) {
                float gx = SetData::gx0 + float(i) * SetData::gCell;
                out->groundH[size_t(j) * size_t(SetData::gnx) + size_t(i)] = k.terrainHeight(gx, gz);
            }
        }
    }
    // Ground-contact study: the worst |height| on the cells this card's walkers tread, before and after flattening
    // (beds deeper than 10 cm - under ice, in rivers - are not ground anyone stands on and are skipped).
    if (k.rawGround && !k.tread.dist.empty()) {
        auto raw = k.rawGround; auto fl = k.flat(raw); float a = 0, b = 0; int n = 0;
        for (int j = 0; j < TreadField::nz; j++) for (int i = 0; i < TreadField::nx; i++) {
            if (!k.tread.hit[size_t(j) * TreadField::nx + size_t(i)]) continue;
            float x = TreadField::x0 + (i + .5f) * TreadField::cell, z = TreadField::z0 + (j + .5f) * TreadField::cell, h = raw(x, z);
            if (h < -.1f) continue;
            a = std::max(a, std::fabs(h)); b = std::max(b, std::fabs(fl(x, z))); n++;
        }
        out->treadRawMax = a; out->treadFlatMax = b; out->treadCells = n;
    }
    // Soft contact blob shadows under photo-tree cards: the cards themselves cast no 3D shadow, so darkening snow
    // terrain vertices softly under each card's foot grounds the forest on the snow without extra draw calls.
    if (!k.treeBlobs.empty()) {
        V3 sd = normalize(e.sunDir);
        float ox = -sd.x * .45f, oz = -sd.z * .45f;
        auto fromSrgb = [](uint8_t u) { float c = u / 255.f; return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); };
        for (auto& vx : k.stat.v) {
            if (vx.c[3] != M_SNOW || vx.n[1] < .5f) continue;
            float best = 0;
            for (auto& b : k.treeBlobs) {
                float dx = vx.p[0] - (b.x + ox * b.r), dz = vx.p[2] - (b.z + oz * b.r);
                float r2 = b.r * b.r;
                if (dx * dx + dz * dz > r2 * 2.5f) continue;
                best = std::max(best, std::exp(-(dx * dx + dz * dz) / (r2 * .65f)));
            }
            if (best > .02f) {
                float k0 = .32f * best;
                vx.c[0] = toSrgb8(fromSrgb(vx.c[0]) * (1.f - k0 * 1.10f));
                vx.c[1] = toSrgb8(fromSrgb(vx.c[1]) * (1.f - k0 * 1.00f));
                vx.c[2] = toSrgb8(fromSrgb(vx.c[2]) * (1.f - k0 * .82f));
            }
        }
    }
    // Upload.
    auto upload = [&](MeshData& m) -> const GpuMesh* {
        if (m.v.empty()) return nullptr;
        auto* g = new GpuMesh(); g->upload(gpu, m); return g;  // owned for the lifetime of the program
    };
    // Emissive bulbs (fairy lights, catenaries, lamp globes) go into meshes that cast no shadow: they are small and
    // self-lit, so their shadows never show, and on lit plates they are a fifth of the set's triangles.
    // Both parts are then cut into spatial chunks (10 m cells near the lens, 30 m to 120 m, 120 m to 400 m, one
    // piece beyond) so each chunk is culled per pass on its own and is shaded only with the point lights that reach it.
    auto chunks = [&](const MeshData& m) {
        std::vector<const GpuMesh*> list;
        const V3 eye = k.eye;
        auto parts = splitTriangles<std::tuple<int, int, int>>(m, [&](size_t t) {
            V3 c{0, 0, 0};
            for (int q = 0; q < 3; q++) { const float* p = m.v[m.i[t + size_t(q)]].p; c = c + V3{p[0], p[1], p[2]} * (1.f / 3); }
            float d = std::hypot(c.x - eye.x, c.z - eye.z);
            int level = d < 40 ? 0 : d < 120 ? 1 : d < 400 ? 2 : 3;
            if (level == 3) return std::tuple<int, int, int>{3, 0, 0};
            float cell = level == 0 ? 10.f : level == 1 ? 30.f : 120.f;
            return std::tuple<int, int, int>{level, int(std::floor(c.x / cell)), int(std::floor(c.z / cell))};
        });
        for (auto& kv : parts) if (const GpuMesh* g = upload(kv.second)) list.push_back(g);
        return list;
    };
    {
        auto parts = splitTriangles<int>(k.stat, [&](size_t t) { return lampTriangle(k.stat, t) ? 1 : 0; });
        if (parts.count(0)) out->statChunks = chunks(parts[0]);
        if (parts.count(1)) out->lampChunks = chunks(parts[1]);
    }
    out->waterChunks = chunks(water);
    out->inst = std::move(k.inst);
    out->lights = std::move(k.lights);
    out->obstacles = std::move(k.obstacles);
    if (!k.solidHit.empty()) {
        out->solids = std::make_unique<SolidField>();
        auto& d = out->solids->dist; d.assign(k.solidHit.size(), 1e9f);
        for (size_t q = 0; q < d.size(); q++) if (k.solidHit[q]) d[q] = 0;
        chamfer(d, SolidField::nx, SolidField::nz, SolidField::cell);
    }
    return out;
}

} // namespace wp
