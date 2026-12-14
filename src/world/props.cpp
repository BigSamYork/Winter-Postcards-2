#include "props.hpp"
#include "../core/random.hpp"

namespace wp {

namespace {
Paint P(V3 c, uint8_t m) { return {c, m}; }
bool mini(Style s) { return s == Style::Miniature; }
V3 lum(V3 c, float k) { return c * k; }
const V3 SNOW = {.93f, .95f, .98f};

void pushLight(std::vector<LightOut>* out, const M4* place, V3 local, V3 color, float radius, float flicker) {
    if (!out) return;
    V3 p = place ? place->point(local) : local;
    out->push_back({p, color, radius, flicker});
}
} // namespace

void snowify(MeshData& m, float amount, uint32_t seed, float minUp) {
    if (amount <= 0) return;
    for (auto& v : m.v) {
        if (v.c[3] == M_SNOW || v.c[3] == M_LAMP || v.c[3] == M_WINDOW || v.c[3] == M_FIRE || v.c[3] == M_GLASSORN || v.c[3] == M_GOLD) continue;
        float up = v.n[1];
        float n = noise2(v.p[0] * 3.1f + v.p[2] * .7f, v.p[2] * 3.1f + v.p[1] * 2.f, seed) * .25f;
        if (up + n > minUp + (1 - amount) * (1 - minUp)) {
            v.c[0] = toSrgb8(SNOW.x); v.c[1] = toSrgb8(SNOW.y); v.c[2] = toSrgb8(SNOW.z); v.c[3] = M_SNOW;
        }
    }
}

// ----------------------------------------------------------------------- trees
MeshData spruce(Style s, uint32_t seed, float H, float snowAmt, float lean, int lights, std::vector<LightOut>* lightsOut, const M4* place, int detail) {
    MeshData m; Rng r(seed);
    const bool mn = mini(s);
    V3 needle = mn ? rgb(0x2f5a3f) : rgb(0x23503a);
    needle = needle * r.range(.85f, 1.12f);
    m.cylinder(M4{}, H * .035f, H * .02f, H * .3f, P(rgb(0x4b3426), M_BARK), detail ? 10 : 6);
    int tiers = mn ? 9 : 7;
    float base = H * .12f, R0 = H * (mn ? .3f : .33f);
    int seg = detail == 2 ? (mn ? 40 : 36) : detail == 1 ? (mn ? 20 : 18) : (mn ? 12 : 10), rings = detail == 2 ? 5 : detail == 1 ? 3 : 2;
    for (int t = 0; t < tiers; t++) {
        float u = t / float(tiers - 1);
        float y0 = mix(base, H * .86f, std::pow(u, .92f));
        float R = R0 * (1 - u * .88f) * r.range(.92f, 1.06f);
        float h = (H - base) / tiers * (mn ? 1.9f : 1.75f);
        float droop = R * (mn ? .12f : .22f);
        int lobes = mn ? 13 + r.below(5) : 7 + r.below(3);
        float ph = r.range(0, TAU);
        uint32_t b = uint32_t(m.v.size());
        // Top surface rings (centre to rim) then underside back to the trunk.
        for (int k = 0; k <= rings; k++) {
            float f = k / float(rings);
            for (int j = 0; j <= seg; j++) {
                float a = TAU * j / seg;
                float lobe = mn ? (0.86f + .14f * noise1(a * lobes / TAU * 2.f + ph, seed + t)) : (.84f + .16f * std::pow(std::fabs(std::cos(a * lobes * .5f + ph)), 3.f));
                float rr = R * f * lobe;
                float y = y0 + h * std::pow(1 - f, 1.25f) - droop * f * f + (mn ? .04f * H * noise2(a * 3, t * 1.7f, seed) * f : 0);
                V3 p{std::cos(a) * rr, y, std::sin(a) * rr};
                V3 n = normalize(V3{std::cos(a) * h * .9f, R * 1.f, std::sin(a) * h * .9f});
                m.add(p + V3{lean * y, 0, 0}, n, P(needle, M_NEEDLES));
            }
        }
        for (int k = 0; k < rings; k++) for (int j = 0; j < seg; j++) {
            uint32_t a = b + k * (seg + 1) + j, c = a + seg + 1; m.quad(a, a + 1, c + 1, c);
        }
        // Underside: rim to trunk, darker.
        uint32_t ub = uint32_t(m.v.size());
        for (int k = 0; k <= 1; k++) for (int j = 0; j <= seg; j++) {
            float a = TAU * j / seg;
            float lobe = mn ? (0.86f + .14f * noise1(a * lobes / TAU * 2.f + ph, seed + t)) : (.84f + .16f * std::pow(std::fabs(std::cos(a * lobes * .5f + ph)), 3.f));
            float rr = k ? H * .03f : R * lobe;
            float y = k ? y0 + h * .25f : y0 - droop;
            m.add({std::cos(a) * rr + lean * y, y, std::sin(a) * rr}, {std::cos(a) * .3f, -1, std::sin(a) * .3f}, P(needle * .55f, M_NEEDLES));
        }
        for (int j = 0; j < seg; j++) m.quad(ub + j, ub + seg + 1 + j, ub + seg + 2 + j, ub + j + 1);
    }
    // Snow load on the upper faces of each tier.
    if (snowAmt > 0) {
        for (auto& v : m.v) {
            if (v.c[3] != M_NEEDLES || v.n[1] < .3f) continue;
            float n = noise2(v.p[0] * 2.3f, v.p[2] * 2.3f + v.p[1] * 1.7f, seed) * .5f + .5f;
            float rad = std::sqrt(v.p[0] * v.p[0] + v.p[2] * v.p[2]);
            if (n * (.6f + .4f * v.n[1]) > 1.05f - snowAmt * .75f && rad > H * .02f) {
                V3 c = mn ? V3{.95f, .96f, .98f} : SNOW;
                v.c[0] = toSrgb8(c.x); v.c[1] = toSrgb8(c.y); v.c[2] = toSrgb8(c.z); v.c[3] = M_SNOW;
                v.p[1] += H * .006f;
            }
        }
    }
    if (lights) {
        // Warm-white fairy lights strung all over the boughs (as the lit spruces of the photographs):
        // bulbs sit on the outer part of each tier's upper surface.
        Rng lr(seed * 7u + 3u);
        int n = int(H * (mn ? 50 : 85));
        for (int k = 0; k < n; k++) {
            int t = std::min(tiers - 1, int(std::pow(lr.uni(), 1.35f) * tiers));  // more bulbs on the bigger, lower tiers
            float u = t / float(tiers - 1);
            float y0 = mix(base, H * .86f, std::pow(u, .92f));
            float R = R0 * (1 - u * .88f);
            float h = (H - base) / tiers * (mn ? 1.9f : 1.75f), droop = R * (mn ? .12f : .22f);
            float f = lr.range(.55f, 1.f), a = lr.range(0, TAU);
            float y = y0 + h * std::pow(1 - f, 1.25f) - droop * f * f;
            V3 p{std::cos(a) * R * f * .9f + lean * y, y + H * .004f, std::sin(a) * R * f * .9f};
            V3 col = V3{1.7f, 1.05f, .42f} * lr.range(.85f, 1.1f);
            if (lr.uni() < .12f) col = V3{1.6f, .7f, .25f};
            if (lights == 2) {  // multicolour strings (shore and town trees)
                const V3 pal[] = {{1.7f, .2f, .15f}, {.25f, 1.4f, .35f}, {.3f, .55f, 1.8f}, {1.7f, 1.2f, .3f}, {1.6f, .5f, 1.2f}};
                col = pal[lr.below(5)];
            }
            m.sphere(M4::trs(p, {}, V3{1, 1, 1} * (H * (mn ? .0075f : .0055f))), P(col * .55f, M_LAMP), 5, 3);
            if (k % 40 == 0) pushLight(lightsOut, place, p, V3{1.3f, .8f, .35f} * .35f, H * 1.2f, .2f);
        }
    }
    m.computeBounds();
    return m;
}

MeshData bareTree(Style s, uint32_t seed, float H, float snowAmt, bool lights, int generations) {
    MeshData m; Rng r(seed); Rng lr(seed * 3u + 1u);
    const float minR = generations > 3 ? H * .004f : 0.f;   // fine twigs of the big street trees stay about a pixel thick
    std::function<void(V3, V3, float, float, int)> branch = [&](V3 a, V3 dir, float len, float rad, int depth) {
        std::vector<V3> pts; std::vector<float> rr;
        V3 p = a; V3 d = dir;
        for (int k = 0; k <= 4; k++) {
            pts.push_back(p); rr.push_back(std::max(minR, rad * (1 - .6f * k / 4.f)));
            d = normalize(d + V3{r.range(-.25f, .25f), r.range(-.05f, .15f), r.range(-.25f, .25f)});
            p = p + d * (len / 4);
        }
        m.tube(pts, rr, P(rgb(0x4a3a30), M_BARK), mini(s) ? 5 : 7);
        if (lights) {  // strings wound round every limb, as the plaza trees of the rink photograph
            for (int k = 0; k < 4; k++) {
                V3 a0 = pts[size_t(k)], a1 = pts[size_t(k) + 1]; float L = length(a1 - a0);
                int nb = std::max(1, int(L / (H * (mini(s) ? .022f : .014f))));
                V3 t = normalize(a1 - a0), b = normalize(cross(t, std::fabs(t.y) > .9f ? V3{1, 0, 0} : V3{0, 1, 0})), u = cross(b, t);
                for (int q = 0; q < nb; q++) {
                    float f = (q + lr.uni()) / nb, ang = lr.range(0, TAU), rad0 = mix(rr[size_t(k)], rr[size_t(k) + 1], f) * 1.15f;
                    V3 pp = mix(a0, a1, f) + (b * std::cos(ang) + u * std::sin(ang)) * rad0;
                    m.sphere(M4::trs(pp, {}, V3{1, 1, 1} * (H * (mini(s) ? .0055f : .004f))), P(V3{1.75f, 1.15f, .5f} * lr.range(.45f, .6f), M_LAMP), 5, 3);
                }
            }
        }
        if (depth == 0) {
            // The big street trees end in sprays of fine twigs, the haze of an elm crown against the sky.
            if (generations > 3) for (int k = 0; k < 7; k++) {
                V3 at = mix(pts[1], pts[4], lr.uni()), td = normalize(dir + V3{lr.range(-1.2f, 1.2f), lr.range(-.1f, .9f), lr.range(-1.2f, 1.2f)});
                float tl = len * lr.range(.5f, 1.f);
                V3 mid = at + td * tl * .5f + V3{lr.range(-.1f, .1f), lr.range(-.05f, .1f), lr.range(-.1f, .1f)} * tl;
                m.tube({at, mid, at + td * tl}, {minR * .9f, minR * .8f, minR * .7f}, P(rgb(0x4a3a30), M_BARK), 4);
            }
            return;
        }
        int n = 2 + r.below(2);
        for (int k = 0; k < n; k++) {
            V3 at = mix(pts[2], pts[4], r.uni());
            V3 nd = normalize(dir + V3{r.range(-1, 1), r.range(.2f, .8f), r.range(-1, 1)});
            branch(at, nd, len * .62f, rad * .55f, depth - 1);
        }
    };
    branch({0, 0, 0}, {0, 1, 0}, H * .45f, H * .035f, generations);
    snowify(m, snowAmt, seed, .5f);
    m.computeBounds(); return m;
}

MeshData shrub(Style s, uint32_t seed, float R, float snowAmt) {
    MeshData m; Rng r(seed);
    for (int k = 0; k < 6; k++) {
        V3 c{r.range(-R, R) * .6f, R * r.range(.3f, .7f), r.range(-R, R) * .6f};
        m.sphere(M4::trs(c, {}, V3{1, .8f, 1} * (R * r.range(.45f, .7f))), P(rgb(0x2a4a32) * r.range(.8f, 1.1f), M_NEEDLES), 12, 8);
    }
    snowify(m, snowAmt, seed, .35f);
    m.computeBounds(); return m;
}

// ----------------------------------------------------------------------- rocks & terrain
MeshData rock(Style s, uint32_t seed, V3 size, float snowAmt, uint8_t mat, V3 color) {
    MeshData m; m.sphere(M4::scale(size), P(color, mat), mini(s) ? 14 : 18, mini(s) ? 9 : 12);
    for (auto& v : m.v) {
        V3 p{v.p[0], v.p[1], v.p[2]};
        float n = fbm2(p.x / size.x * 1.3f + p.z / size.z, p.y / size.y * 1.3f + p.z * .7f / size.z, 4, seed);
        float k = 1 + .28f * n; if (mini(s)) k = 1 + .18f * n;
        v.p[0] *= k; v.p[1] = std::max(v.p[1] * k, -size.y * .3f); v.p[2] *= k;
    }
    // Recompute normals from faces.
    std::vector<V3> nn(m.v.size());
    for (size_t i = 0; i + 2 < m.i.size(); i += 3) {
        auto& a = m.v[m.i[i]]; auto& b = m.v[m.i[i + 1]]; auto& c = m.v[m.i[i + 2]];
        V3 pa{a.p[0], a.p[1], a.p[2]}, pb{b.p[0], b.p[1], b.p[2]}, pc{c.p[0], c.p[1], c.p[2]};
        V3 fn = cross(pb - pa, pc - pa);
        nn[m.i[i]] += fn; nn[m.i[i + 1]] += fn; nn[m.i[i + 2]] += fn;
    }
    for (size_t k = 0; k < m.v.size(); k++) {
        V3 n = normalize(nn[k]); V3 o{m.v[k].p[0], m.v[k].p[1], m.v[k].p[2]};
        if (dot(n, o) < 0) n = -n;
        m.v[k].n[0] = n.x; m.v[k].n[1] = n.y; m.v[k].n[2] = n.z;
    }
    snowify(m, snowAmt, seed, .45f);
    m.computeBounds(); return m;
}

MeshData mountainRange(Style s, uint32_t seed, float x0, float x1, float zN, float zF, float peak, float snowLine, int nx, int nz) {
    MeshData m;
    auto h = [&](float x, float z) {
        float u = (z - zN) / (zF - zN);  // 0 near .. 1 far (z decreasing)
        float ridge = 0, a = 1, f = 1.f / (x1 - x0) * 3.f;
        for (int o = 0; o < 5; o++) {
            float n = 1 - std::fabs(noise2(x * f + o * 7.1f, z * f * .6f + o * 3.3f, seed + o));
            ridge += n * n * a; a *= .5f; f *= 2.1f;
        }
        float profile = smooth(u * 1.6f) * (1 - smooth((u - .75f) * 3));
        // The near edge comes down to the ground: a range seen close up never shows a floating cliff edge.
        return peak * ridge * .75f * (.35f + .65f * profile) * smoothstep(0.f, .14f, u) * (mini(s) ? .95f : 1.f);
    };
    m.grid(x0, zF, x1, zN, nx, nz, h, [&](float x, float y, float z, V3 n) {
        float noise = noise2(x * .02f, z * .02f, seed + 9) * .15f * peak;
        bool snowy = (y + noise > snowLine && n.y > .45f) || n.y > .78f;
        return snowy ? P(SNOW, M_SNOW) : P(rgb(0x5d5a5e) * (mini(s) ? 1.1f : 1.f), M_ROCK);
    });
    m.computeBounds(); return m;
}

MeshData snowMound(Style s, uint32_t seed, V3 size) {
    MeshData m; m.sphere(M4::scale(size), P(SNOW, M_SNOW), 20, 10);
    for (auto& v : m.v) { if (v.p[1] < 0) v.p[1] = 0; v.p[1] *= 1 + .1f * noise2(v.p[0] * 2, v.p[2] * 2, seed); }
    m.computeBounds(); return m;
}

MeshData iceFloe(Style s, uint32_t seed, float R, float thick, float snowCover) {
    MeshData m; Rng r(seed);
    int n = mini(s) ? 14 : 22;
    std::vector<V2> poly;
    for (int k = 0; k < n; k++) {
        float a = TAU * k / n; float rr = R * (0.75f + .35f * noise1(a * 2.2f, seed)) * r.range(.92f, 1.05f);
        poly.push_back({std::cos(a) * rr, std::sin(a) * rr * r.range(.55f, .75f)});
    }
    // Top (snow), sides (ice), slight dome.
    uint32_t c = m.add({0, thick * 1.25f, 0}, {0, 1, 0}, P(SNOW, M_SNOW));
    uint32_t top0 = uint32_t(m.v.size());
    for (auto p : poly) m.add({p.x, thick, p.y}, normalize(V3{p.x * .15f / R, 1, p.y * .15f / R}), P(SNOW, M_SNOW));
    for (int k = 0; k < n; k++) m.tri(c, top0 + (k + 1) % n, top0 + k);
    for (int k = 0; k < n; k++) {
        V2 a = poly[size_t(k)], b = poly[size_t((k + 1) % n)];
        V3 nn = normalize(V3{a.x + b.x, 0, a.y + b.y});
        uint32_t i0 = m.add({a.x, thick, a.y}, nn, P(rgb(0xbcd6e4), M_ICE)), i1 = m.add({b.x, thick, b.y}, nn, P(rgb(0xbcd6e4), M_ICE));
        uint32_t i2 = m.add({b.x * 1.03f, -thick * .5f, b.y * 1.03f}, nn, P(rgb(0x6e9fb8), M_ICE)), i3 = m.add({a.x * 1.03f, -thick * .5f, a.y * 1.03f}, nn, P(rgb(0x6e9fb8), M_ICE));
        m.quad(i0, i3, i2, i1);
    }
    (void)snowCover;
    m.computeBounds(); return m;
}

// ----------------------------------------------------------------------- buildings
MeshData building(Style s, const BuildingOpts& o, std::vector<LightOut>* lights, const M4* place) {
    MeshData m; Rng r(o.seed); const bool mn = mini(s);
    float w = o.w, d = o.d, H = o.h * o.floors;
    float bevel = mn ? .06f : .12f;
    // Precompute door & front-window openings so log walls split cleanly around every opening (no logs across glass — Item 7.2!).
    std::vector<float> doors;
    if (o.units >= 2) doors = {-w * .25f, w * .25f}; else doors = {o.shopfront ? -w * .32f : 0.f};
    auto nearDoor = [&](float x) { for (float dx : doors) if (std::fabs(x - dx) <= .8f) return true; return false; };
    struct Opening { float x0, x1, y0, y1; };
    std::vector<Opening> frontOpen;
    if (o.logs) {
        const float lift = o.decks ? .5f : 0.f;
        for (float dx : doors) frontOpen.push_back({dx - .54f, dx + .54f, lift, 2.22f + lift});
        for (int f = 0; f < o.floors; f++) {
            float y = f * o.h + (f == 0 ? 1.4f : o.h * .55f);
            if (o.shopfront && f == 0) {
                frontOpen.push_back({w * .12f - w * .25f - .08f, w * .12f + w * .25f + .08f, 1.3f - .83f, 1.3f + .83f});
            } else {
                int nw = std::max(2, int(w / 2.6f));
                float hh = (f > 0 && o.flatRoof) ? 1.5f : 1.0f;
                for (int k = 0; k < nw; k++) {
                    float x = nw == 2 ? (k ? 1 : -1) * w * .28f : -w / 2 + w * (k + .5f) / nw;
                    if (!nearDoor(x) || f > 0) frontOpen.push_back({x - .48f, x + .48f, y - hh * .5f - .08f, y + hh * .5f + .08f});
                }
            }
        }
    }
    // Walls.
    if (o.logs) {
        int rows = int(H / .26f);
        for (int k = 0; k < rows; k++) {
            float y = .13f + k * .26f;
            V3 c = o.wall * r.range(.85f, 1.1f);
            // Split front log cleanly around all door & window openings so zero logs ever cross glass!
            std::vector<std::pair<float, float>> segs = {{-w / 2 - .15f, w / 2 + .15f}};
            for (const auto& op : frontOpen) {
                if (y + .14f <= op.y0 || y - .14f >= op.y1) continue;
                std::vector<std::pair<float, float>> next;
                for (auto [a, b] : segs) {
                    if (op.x1 <= a || op.x0 >= b) { next.push_back({a, b}); continue; }
                    if (a < op.x0 - .02f) next.push_back({a, op.x0});
                    if (b > op.x1 + .02f) next.push_back({op.x1, b});
                }
                segs.swap(next);
            }
            for (auto [a, b] : segs) {
                if (b - a > .04f)
                    m.cylinder(M4::trs({a, y, d / 2}, Q::rz(-PI / 2)), .14f, .14f, b - a, P(c, M_WOOD), 10, true);
            }
            m.cylinder(M4::trs({-w / 2 - .15f, y, -d / 2}, Q::rz(-PI / 2)), .14f, .14f, w + .3f, P(c, M_WOOD), 10, true);
            m.cylinder(M4::trs({w / 2, y + .13f, d / 2 + .15f}, Q::rx(-PI / 2)), .14f, .14f, d + .3f, P(c, M_WOOD), 10, true);
            m.cylinder(M4::trs({-w / 2, y + .13f, d / 2 + .15f}, Q::rx(-PI / 2)), .14f, .14f, d + .3f, P(c, M_WOOD), 10, true);
        }
        m.box(M4::translate({0, H / 2, -.02f}), {w / 2 - .06f, H / 2, d / 2 - .07f}, P(o.wall * .55f, M_WOOD));
    } else {
        m.roundBox(M4::translate({0, H / 2, 0}), {w / 2, H / 2, d / 2}, bevel, P(o.wall, o.brick ? M_BRICK : o.wallMat), 2);
        // Corner trims and a plinth.
        m.box(M4::translate({0, .25f, 0}), {w / 2 + .04f, .25f, d / 2 + .04f}, P(rgb(0x5a5552), M_STONE));
        for (int f = 1; f < o.floors; f++) m.box(M4::translate({0, o.h * f, d / 2 + .03f}), {w / 2 + .02f, .06f, .05f}, P(o.trim, M_PAINT));
    }
    // Gable roof (ridge along x), with thick snow on top.
    float rh = o.flatRoof ? 0.f : d * .5f * o.roofPitch, over = .45f;
    if (o.flatRoof) {
        // Commercial block: corbelled cornice and parapet with a snow cap.
        m.box(M4::translate({0, H + .1f, d / 2 + .12f}), {w / 2 + .1f, .18f, .14f}, P(o.trim * .8f, M_STONE));
        m.box(M4::translate({0, H + .45f, 0}), {w / 2, .3f, d / 2}, P(o.wall, o.brick ? M_BRICK : o.wallMat));
        m.roundBox(M4::translate({0, H + .8f, 0}), {w / 2 + .04f, .07f, d / 2 + .04f}, .05f, o.roofSnow ? P(SNOW, M_SNOW) : P(o.roof, M_ROOF), 2);
    } else for (int side = -1; side <= 1; side += 2) {
        float ang = std::atan2(rh, d / 2);
        float slope = std::sqrt(rh * rh + d * d / 4) + over;
        M4 t = M4::trs({0, H + rh / 2 - over * std::sin(ang) * .5f, side * (d / 4 + over * .5f * std::cos(ang))}, Q::rx(side * ang));
        m.roundBox(t, {w / 2 + over, .09f, slope / 2}, .05f, P(o.roof, M_ROOF), 2);
        M4 ts = M4::trs({0, H + rh / 2 - over * std::sin(ang) * .5f + .14f, side * (d / 4 + over * .5f * std::cos(ang))}, Q::rx(side * ang));
        m.roundBox(ts, {w / 2 + over + .05f, mn ? .1f : .13f, slope / 2 + .02f}, mn ? .09f : .12f, P(SNOW, M_SNOW), 3);
    }
    // Gable ends.
    if (!o.flatRoof) for (int side = -1; side <= 1; side += 2) {
        uint32_t a = m.add({side * w / 2, H, d / 2}, {float(side), 0, 0}, P(o.wall, o.brick ? M_BRICK : o.wallMat));
        uint32_t b = m.add({side * w / 2, H, -d / 2}, {float(side), 0, 0}, P(o.wall, o.brick ? M_BRICK : o.wallMat));
        uint32_t c = m.add({side * w / 2, H + rh, 0}, {float(side), 0, 0}, P(o.wall, o.brick ? M_BRICK : o.wallMat));
        m.tri(a, b, c);
    }
    // Snow drifts at the base.
    m.sphere(M4::trs({0, 0, d / 2 + .2f}, {}, {w / 2 + .3f, .25f, .5f}), P(SNOW, M_SNOW), 20, 8);
    // Chimney.
    if (o.chimney && !o.flatRoof) {
        float cx = w * .28f * (r.uni() < .5f ? -1 : 1);
        m.box(M4::translate({cx, H + rh * .8f, -d * .12f}), {.28f, rh * .6f + .4f, .28f}, P(rgb(0x7a4a3a), o.brick ? M_BRICK : M_STONE));
        m.box(M4::translate({cx, H + rh * 1.4f + .45f, -d * .12f}), {.32f, .06f, .32f}, P(rgb(0x5a3a30), M_STONE));
        m.cylinder(M4::translate({cx, H + rh * 1.4f + .45f, -d * .12f}), .09f, .08f, .25f, P(rgb(0x8a4a32), M_STONE), 8);
    }
    // Door(s), with an entry deck and steps when asked.
    for (float doorX : doors) {
        const float lift = o.decks ? .5f : 0.f;
        const float dz = o.logs ? .10f : 0.f;
        if (o.logs) {
            // Deep timber door jamb casings & heavy header lintel sealing log ends cleanly
            for (int sd = -1; sd <= 1; sd += 2)
                m.box(M4::translate({doorX + sd * .52f, 1.08f + lift, d / 2 + .06f}), {.055f, 1.08f, .12f}, P(o.trim * .85f, M_WOOD));
            m.box(M4::translate({doorX, 2.20f + lift, d / 2 + .07f}), {.62f, .075f, .13f}, P(o.trim * .85f, M_WOOD));
        }
        m.box(M4::translate({doorX, 1.05f + lift, d / 2 + .04f + dz * .3f}), {.48f, 1.05f, .05f}, P(o.door, M_PAINT));
        m.box(M4::translate({doorX, 2.18f + lift, d / 2 + .06f + dz * .5f}), {.58f, .07f, .07f}, P(o.trim, M_PAINT));
        m.sphere(M4::trs({doorX + .3f, 1.0f + lift, d / 2 + .1f + dz * .3f}, {}, V3{.035f, .035f, .035f}), P(rgb(0xd9b13b), M_GOLD), 8, 6);
        if (o.wreath) {
            MeshData wr = wreath(s, .26f);
            m.append(wr, M4::trs({doorX, 1.6f + lift, d / 2 + .1f + dz * .35f}, Q::rx(PI / 2)));
        }
        if (o.decks) {
            const float top = .55f, half = std::min(1.6f, w * .2f), deep = 1.8f, z0 = d / 2 + deep / 2;
            V3 plank = o.wall * .8f;
            m.box(M4::translate({doorX, top - .08f, z0}), {half, .08f, deep / 2}, P(plank, M_WOOD));
            m.roundBox(M4::translate({doorX, top + .03f, z0}), {half - .05f, .05f, deep / 2 - .05f}, .03f, P(SNOW, M_SNOW), 2);
            for (int sd = -1; sd <= 1; sd += 2) {
                float x = doorX + sd * (half - .05f);
                for (int q = 0; q < 2; q++) m.box(M4::translate({x, top + .45f, d / 2 + .1f + q * (deep - .2f)}), {.05f, .45f, .05f}, P(plank, M_WOOD));
                m.box(M4::translate({x, top + .88f, z0}), {.05f, .05f, deep / 2}, P(plank, M_WOOD));
                m.box(M4::translate({x, top + .96f, z0}), {.07f, .04f, deep / 2}, P(SNOW, M_SNOW));
            }
            for (int q = 0; q < 3; q++) {   // steps down from the front of the deck
                float y = top - (q + 1) * top / 4, z = d / 2 + deep + .17f + q * .32f;
                m.box(M4::translate({doorX, y, z}), {.62f, top / 8, .17f}, P(plank, M_WOOD));
                m.box(M4::translate({doorX, y + top / 8 + .02f, z}), {.6f, .03f, .15f}, P(SNOW, M_SNOW));
            }
        }
    }
    // Windows (lit) — deep recessed timber casings on log buildings so glass & muntins sit cleanly proud of log walls!
    auto window = [&](float x, float y, float ww, float hh) {
        if (o.logs) {
            // Architectural recessed log-cabin window casing: vertical jambs, deep header lintel, projecting sill,
            // clean glowing recessed glass, crisp 4-pane muntins & snow-drifted sill ledge!
            V3 casCol = o.trim * .88f;
            for (int sd = -1; sd <= 1; sd += 2)
                m.box(M4::translate({x + sd * (ww * .5f + .055f), y, d / 2 + .06f}), {.055f, hh * .5f + .08f, .12f}, P(casCol, M_WOOD));
            m.box(M4::translate({x, y + hh * .5f + .065f, d / 2 + .07f}), {ww * .5f + .14f, .065f, .13f}, P(casCol, M_WOOD));
            m.box(M4::translate({x, y - hh * .5f - .06f, d / 2 + .09f}), {ww * .5f + .15f, .055f, .15f}, P(casCol, M_WOOD));
            m.box(M4::translate({x, y, d / 2 + .06f}), {ww * .5f, hh * .5f, .02f}, P(o.lit ? rgb(0xffc77a) : rgb(0x30384a), o.lit ? M_WINDOW : M_GLOSSY));
            m.box(M4::translate({x, y, d / 2 + .09f}), {.028f, hh * .5f, .022f}, P(o.trim, M_WOOD));
            m.box(M4::translate({x, y, d / 2 + .09f}), {ww * .5f, .028f, .022f}, P(o.trim, M_WOOD));
            m.roundBox(M4::translate({x, y - hh * .5f - .01f, d / 2 + .175f}), {ww * .5f + .14f, .042f, .075f}, .025f, P(SNOW, M_SNOW), 1);
        } else {
            m.box(M4::translate({x, y, d / 2 + .02f}), {ww / 2 + .08f, hh / 2 + .08f, .04f}, P(o.trim, M_PAINT));
            m.box(M4::translate({x, y, d / 2 + .05f}), {ww / 2, hh / 2, .02f}, P(o.lit ? rgb(0xffc77a) : rgb(0x30384a), o.lit ? M_WINDOW : M_GLOSSY));
            m.box(M4::translate({x, y, d / 2 + .075f}), {.025f, hh / 2, .02f}, P(o.trim, M_PAINT));
            m.box(M4::translate({x, y, d / 2 + .075f}), {ww / 2, .025f, .02f}, P(o.trim, M_PAINT));
            m.box(M4::translate({x, y - hh / 2 - .1f, d / 2 + .12f}), {ww / 2 + .12f, .05f, .12f}, P(SNOW, M_SNOW));
        }
        if (o.lit) pushLight(lights, place, {x, y, d / 2 + .8f}, V3{1.f, .62f, .3f} * .5f, 4.5f, .05f);
    };
    for (int f = 0; f < o.floors; f++) {
        float y = f * o.h + (f == 0 ? 1.4f : o.h * .55f);
        if (o.shopfront && f == 0) {
            window(w * .12f, 1.3f, w * .5f, 1.5f);
            // Awning.
            m.roundBox(M4::trs({w * .12f, 2.35f, d / 2 + .45f}, Q::rx(.35f)), {w * .3f, .04f, .45f}, .03f, P(o.awning, M_CLOTH), 2);
            for (int k = 0; k < 6; k++) m.box(M4::trs({w * .12f - w * .3f + (k + .5f) * w * .1f, 2.35f, d / 2 + .46f}, Q::rx(.35f)), {w * .025f, .045f, .46f}, P(SNOW * .95f, M_CLOTH));
        } else {
            // Wide (commercial) fronts get a row of windows rather than a pair.
            int nw = std::max(2, int(w / 2.6f));
            for (int k = 0; k < nw; k++) {
                float x = nw == 2 ? (k ? 1 : -1) * w * .28f : -w / 2 + w * (k + .5f) / nw;
                if (!nearDoor(x) || f > 0) window(x, y, .8f, f > 0 && o.flatRoof ? 1.5f : 1.0f);
            }
        }
    }
    // Christmas dressing for night streets: bulbs strung along the eaves, the floor lines and round the windows.
    if (o.outline || o.garland) {
        Rng q(o.seed * 5u + 2u);
        const float zf = d / 2 + .13f, sp = (mn ? .2f : .14f) * o.bulbScale, br = (mn ? .028f : .02f) * o.bulbScale;
        auto bulbLine = [&](V3 a, V3 b) {
            int n = std::max(2, int(length(b - a) / sp));
            for (int k = 0; k <= n; k++) {
                V3 c = V3{1.75f, 1.12f, .48f} * q.range(.48f, .58f);
                if (o.outlineColour) { const V3 pal[] = {{1.8f, .22f, .15f}, {.25f, 1.5f, .35f}, {.3f, .6f, 1.9f}, {1.8f, 1.25f, .3f}}; c = pal[k % 4] * .55f; }
                m.sphere(M4::trs(mix(a, b, k / float(n)) + V3{0, -.03f, 0}, {}, V3{br, br * 1.2f, br}), P(c, M_LAMP), 5, 3);
            }
        };
        if (o.outline) {
            float eave = o.flatRoof ? H + .75f : H + .05f;
            bulbLine({-w / 2, eave, zf + (o.flatRoof ? .06f : .3f)}, {w / 2, eave, zf + (o.flatRoof ? .06f : .3f)});
            for (int f = 1; f < o.floors; f++) bulbLine({-w / 2, o.h * f + .08f, zf}, {w / 2, o.h * f + .08f, zf});
            for (int sd = -1; sd <= 1; sd += 2) bulbLine({sd * (w / 2 + .05f), .3f, zf}, {sd * (w / 2 + .05f), eave, zf});
            pushLight(lights, place, {0, eave, d / 2 + 1.5f}, V3{1.4f, .85f, .4f} * .5f, w * 1.2f, .05f);
        }
        if (o.garland) {
            // Evergreen swag over the shop front, studded with warm bulbs.
            std::vector<V3> pts; std::vector<float> rr;
            for (int k = 0; k <= 40; k++) {
                float t = k / 40.f, sw = std::fabs(std::sin(t * PI * 3));
                pts.push_back({-w / 2 + .1f + (w - .2f) * t, o.garlandY - .22f * sw, zf + .12f}); rr.push_back(.11f);
            }
            m.tube(pts, rr, P(rgb(0x1f4a2c), M_NEEDLES), 6);
            for (int k = 0; k < int(w * 9); k++) {
                V3 p = pts[size_t(q.below(41))] + V3{q.range(-.1f, .1f), q.range(-.1f, .1f), .08f};
                m.sphere(M4::trs(p, {}, V3{1, 1, 1} * br), P(V3{1.75f, 1.12f, .48f} * .55f, M_LAMP), 5, 3);
            }
            pushLight(lights, place, {0, o.garlandY - .15f, d / 2 + 1.2f}, V3{1.5f, .9f, .4f} * .6f, 6, .05f);
        }
    }
    snowify(m, .0f, o.seed);
    m.computeBounds(); return m;
}

// ----------------------------------------------------------------------- street furniture
MeshData lamppost(Style s, float h, std::vector<LightOut>* lights, const M4* place, V3 lampColor) {
    MeshData m; V3 iron = rgb(0x1e2224);
    m.cylinder(M4{}, .12f, .09f, .35f, P(iron, M_METAL), 12);
    m.cylinder(M4::translate({0, .35f, 0}), .05f, .04f, h - .35f, P(iron, M_METAL), 10);
    m.torus(M4::translate({0, h * .55f, 0}), .06f, .015f, P(iron, M_METAL), 12, 6);
    // Lantern head.
    m.cylinder(M4::translate({0, h, 0}), .07f, .14f, .08f, P(iron, M_METAL), 8);
    m.cylinder(M4::translate({0, h + .08f, 0}), .13f, .11f, .3f, P(lampColor * .9f, M_LAMP), 8);
    m.cone(M4::translate({0, h + .38f, 0}), .2f, .2f, P(iron, M_METAL), 8);
    m.cone(M4::translate({0, h + .42f, 0}), .19f, .12f, P(SNOW, M_SNOW), 8);
    pushLight(lights, place, {0, h + .2f, 0}, lampColor * 1.6f, 9, .04f);
    m.computeBounds(); return m;
}

MeshData fence(Style s, float L, float h, uint32_t seed, V3 c) {
    // Rustic weathered split-rail timber fence with irregular hand-hewn cedar posts, iron tie bolts, organic rails & wind-sculpted snow ledges (Item 7.1).
    MeshData m; Rng r(seed); int posts = std::max(2, int(L / 1.55f) + 1);
    std::vector<float> postX(posts, 0.f);
    for (int k = 0; k < posts; k++) {
        float x = -L / 2 + L * k / (posts - 1);
        postX[size_t(k)] = x;
        float ph = h * r.range(.96f, 1.07f);
        float tiltZ = r.range(-.035f, .035f), tiltX = r.range(-.025f, .025f);
        V3 pc = c * r.range(.80f, 1.12f);
        // Hewn rough cedar post (M_BARK for natural timber grain & knots)
        m.cylinder(M4::trs({x, -.05f, 0}, Q::rz(tiltZ) * Q::rx(tiltX)), .068f, .058f, ph + .05f, P(pc, M_BARK), 9);
        // Iron lag bolt / mortise strap collar near top rail
        m.cylinder(M4::trs({x, h * .78f, 0}, Q::rz(tiltZ)), .064f, .064f, .035f, P(rgb(0x282626), M_METAL), 8);
        // Organic wind-drifted snow cap on post top & soft snow mound around base
        m.sphere(M4::trs({x + .008f, ph + .018f, .005f}, {}, {.078f, .048f, .076f}), P(SNOW, M_SNOW), 10, 6);
        m.sphere(M4::trs({x, .03f, 0}, {}, {.18f, .085f, .16f}), P(SNOW, M_SNOW), 10, 5);
    }
    // Hand-hewn split rails spanning bay-to-bay with natural organic sag, taper & uneven snow ledges
    for (int k = 0; k < posts - 1; k++) {
        float x0 = postX[size_t(k)], x1 = postX[size_t(k + 1)];
        for (int rl = 0; rl < 2; rl++) {
            float y0 = h * (.34f + .44f * rl) + r.range(-.025f, .025f);
            float y1 = h * (.34f + .44f * rl) + r.range(-.025f, .025f);
            float sag = r.range(-.028f, -.006f);
            float zOff = (rl & 1 ? .042f : .036f) + r.range(-.008f, .008f);
            V3 rc = c * r.range(.78f, 1.14f);
            std::vector<V3> pts; std::vector<float> rads;
            for (int q = 0; q <= 6; q++) {
                float u = q / 6.f;
                pts.push_back({mix(x0 - .04f, x1 + .04f, u), mix(y0, y1, u) + sag * std::sin(PI * u), zOff + .008f * std::sin(u * PI * 2.f)});
                rads.push_back(.038f * r.range(.92f, 1.08f));
            }
            m.tube(pts, rads, P(rc, M_BARK), 7);
            // Organic snow pillow perched along the upper edge of each split rail
            std::vector<V3> spts = pts; std::vector<float> srads;
            for (size_t q = 0; q < spts.size(); q++) {
                float u = q / float(spts.size() - 1);
                spts[q].y += .034f + .012f * std::sin(u * PI * 3.f + k);
                srads.push_back(.026f * (.65f + .55f * std::sin(PI * u)));
            }
            m.tube(spts, srads, P(SNOW, M_SNOW), 6);
        }
    }
    m.computeBounds(); return m;
}

MeshData bench(Style s) {
    MeshData m;
    for (int k = 0; k < 3; k++) m.roundBox(M4::translate({0, .45f, -.1f + k * .1f}), {.75f, .02f, .04f}, .01f, P(rgb(0x6b4a30), M_WOOD), 1);
    for (int k = -1; k <= 1; k += 2) m.box(M4::translate({k * .6f, .22f, 0}), {.03f, .22f, .15f}, P(rgb(0x1e2224), M_METAL));
    m.roundBox(M4::translate({0, .5f, 0}), {.76f, .05f, .16f}, .04f, P(SNOW, M_SNOW), 2);
    m.computeBounds(); return m;
}

MeshData signpost(Style s, V3 board, float w, float h) {
    MeshData m;
    for (int k = -1; k <= 1; k += 2) m.cylinder(M4::translate({k * w * .4f, 0, 0}), .04f, .035f, 1.2f + h, P(rgb(0x4a3a2a), M_WOOD), 8);
    m.roundBox(M4::translate({0, 1.1f + h / 2, .04f}), {w / 2, h / 2, .03f}, .02f, P(board, M_PAINT), 1);
    m.roundBox(M4::translate({0, 1.1f + h + .04f, .04f}), {w / 2 + .02f, .04f, .05f}, .03f, P(SNOW, M_SNOW), 1);
    m.computeBounds(); return m;
}

MeshData lantern(Style s, std::vector<LightOut>* lights, const M4* place) {
    MeshData m; V3 iron = rgb(0x22201e);
    m.box(M4::translate({0, .02f, 0}), {.08f, .02f, .08f}, P(iron, M_METAL));
    m.box(M4::translate({0, .14f, 0}), {.06f, .1f, .06f}, P(rgb(0xffc06a), M_LAMP));
    for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) m.box(M4::translate({a * .065f, .14f, b * .065f}), {.01f, .11f, .01f}, P(iron, M_METAL));
    m.cone(M4::translate({0, .25f, 0}), .1f, .08f, P(iron, M_METAL), 4);
    m.torus(M4::trs({0, .36f, 0}, Q::rx(PI / 2)), .03f, .006f, P(iron, M_METAL), 10, 4);
    pushLight(lights, place, {0, .15f, 0}, V3{1.3f, .75f, .35f}, 4, .25f);
    m.computeBounds(); return m;
}

MeshData stringLights(Style s, const std::vector<V3>& path, int bulbs, uint32_t seed, std::vector<LightOut>* lights, float sag, bool warmWhite, bool blink) {
    MeshData m; Rng r(seed);
    const V3 cols[] = {{1.6f, .2f, .12f}, {.2f, 1.2f, .3f}, {1.5f, 1.0f, .3f}, {.3f, .5f, 1.6f}, {1.5f, .6f, .15f}};
    std::vector<V3> wire;
    float total = 0; for (size_t k = 1; k < path.size(); k++) total += length(path[k] - path[k - 1]);
    for (int k = 0; k <= bulbs; k++) {
        float d = total * k / bulbs, acc = 0; V3 p = path.back();
        for (size_t q = 1; q < path.size(); q++) {
            float l = length(path[q] - path[q - 1]);
            if (acc + l >= d) { float t = (d - acc) / l; p = mix(path[q - 1], path[q], t); p.y -= sag * 4 * t * (1 - t); break; }
            acc += l;
        }
        wire.push_back(p);
    }
    m.tube(wire, std::vector<float>(wire.size(), .006f), P(rgb(0x1a2a1a), M_PAINT), 4);
    for (int k = 0; k <= bulbs; k++) {
        V3 c = warmWhite ? V3{1.75f, 1.15f, .5f} : cols[(k + seed) % 5];
        m.sphere(M4::trs(wire[size_t(k)] + V3{0, -.03f, 0}, {}, {.022f, .032f, .022f}), P(c * .55f, blink ? M_BLINKLAMP : M_LAMP), 6, 4);
        if (lights && k % 6 == 3) lights->push_back({wire[size_t(k)], c * .25f, 3.f, blink ? .45f : .2f});
    }
    m.computeBounds(); return m;
}

// ----------------------------------------------------------------------- festive
MeshData snowman(Style s, uint32_t seed, float k, bool hat, V3 scarf, bool arms) {
    MeshData m; Rng r(seed); const bool mn = mini(s);
    float r0 = .42f * k, r1 = .31f * k, r2 = .22f * k;
    float y0 = r0 * .85f, y1 = y0 + r0 * .8f + r1 * .75f, y2 = y1 + r1 * .8f + r2 * .8f;
    Paint sp = P(SNOW, M_SNOW);
    m.sphere(M4::trs({0, y0, 0}, {}, {r0, r0 * .92f, r0}), sp, 28, 16);
    m.sphere(M4::trs({0, y1, 0}, {}, {r1, r1 * .95f, r1}), sp, 24, 14);
    m.sphere(M4::trs({0, y2, 0}, {}, {r2, r2, r2}), sp, 22, 14);
    // Coal eyes, smile, buttons.
    Paint coal = P(rgb(0x141414), M_GLOSSY);
    for (int sd = -1; sd <= 1; sd += 2) m.sphere(M4::trs({sd * r2 * .35f, y2 + r2 * .25f, r2 * .9f}, {}, V3{1, 1, 1} * (r2 * (mn ? .1f : .12f))), coal, 8, 6);
    for (int q = 0; q < 5; q++) { float a = (q - 2) * .32f; m.sphere(M4::trs({std::sin(a) * r2 * .55f, y2 - r2 * .3f - std::cos(a) * r2 * .08f, std::cos(a) * r2 * .9f}, {}, V3{1, 1, 1} * (r2 * .06f)), coal, 6, 4); }
    for (int q = 0; q < 3; q++) m.sphere(M4::trs({0, y1 + r1 * (.45f - q * .4f), r1 * .96f}, {}, V3{1, 1, 1} * (r1 * .09f)), coal, 8, 6);
    // Carrot nose.
    m.cone(M4::trs({0, y2, r2 * .92f}, Q::rx(PI / 2)), r2 * .12f, r2 * (mn ? .7f : .9f), P(rgb(0xe8701a), M_PAINT), 10);
    // Scarf.
    m.torus(M4::translate({0, y1 + r1 * .78f, 0}), r1 * .72f, r1 * .16f, P(scarf, M_KNIT), 20, 8);
    m.roundBox(M4::trs({r1 * .5f, y1 + r1 * .3f, r1 * .75f}, Q::rz(.2f)), {r1 * .14f, r1 * .4f, r1 * .05f}, r1 * .04f, P(scarf, M_KNIT), 2);
    // Twig arms.
    for (int sd = -1; arms && sd <= 1; sd += 2) {
        V3 a{sd * r1 * .9f, y1 + r1 * .1f, 0}, b = a + V3{sd * .42f * k, .25f * k, .05f * k};
        m.tube({a, mix(a, b, .5f) + V3{0, .03f * k, 0}, b}, {.02f * k, .016f * k, .01f * k}, P(rgb(0x4a3526), M_BARK), 5);
        V3 c = mix(a, b, .7f); m.tube({c, c + V3{sd * .08f * k, .12f * k, 0}}, {.01f * k, .006f * k}, P(rgb(0x4a3526), M_BARK), 4);
    }
    if (hat) {
        m.cylinder(M4::translate({0, y2 + r2 * .8f, 0}), r2 * 1.15f, r2 * 1.15f, r2 * .08f, P(rgb(0x1a1a1c), M_CLOTH), 20);
        m.cylinder(M4::translate({0, y2 + r2 * .85f, 0}), r2 * .72f, r2 * .7f, r2 * .9f, P(rgb(0x1a1a1c), M_CLOTH), 20);
        m.cylinder(M4::translate({0, y2 + r2 * 1.0f, 0}), r2 * .735f, r2 * .735f, r2 * .14f, P(rgb(0xb3121b), M_CLOTH), 20, false);
    }
    m.computeBounds(); return m;
}

MeshData wreath(Style s, float R) {
    MeshData m; Rng r(77);
    m.torus(M4{}, R, R * .26f, P(rgb(0x1f4a2c), M_NEEDLES), 28, 10);
    for (int k = 0; k < 40; k++) {
        float a = r.range(0, TAU); V3 c{std::cos(a) * R, r.range(-1, 1) * R * .12f, std::sin(a) * R};
        m.sphere(M4::trs(c + normalize(c) * (R * r.range(-.1f, .15f)), {}, V3{1, 1, 1} * (R * .11f)), P(rgb(0x24553a) * r.range(.8f, 1.2f), M_NEEDLES), 6, 4);
    }
    for (int k = 0; k < 9; k++) { float a = TAU * k / 9 + .3f; m.sphere(M4::trs({std::cos(a) * R * 1.05f, R * .2f, std::sin(a) * R * 1.05f}, {}, V3{1, 1, 1} * (R * .07f)), P(rgb(0xb3121b), M_GLOSSY), 8, 6); }
    // Bow at the bottom (z+ is "down" when the wreath is stood up with rx(pi/2)).
    V3 b{0, R * .25f, R * 1.0f};
    for (int sd = -1; sd <= 1; sd += 2) m.sphere(M4::trs(b + V3{sd * R * .25f, 0, 0}, Q::rz(sd * .4f), {R * .26f, R * .12f, R * .15f}), P(rgb(0xc4161c), M_CLOTH), 12, 8);
    for (int sd = -1; sd <= 1; sd += 2) m.roundBox(M4::trs(b + V3{sd * R * .15f, 0, R * .35f}, Q::ry(sd * .3f)), {R * .07f, R * .02f, R * .35f}, R * .015f, P(rgb(0xc4161c), M_CLOTH), 1);
    m.computeBounds(); return m;
}

MeshData giftBox(Style s, V3 size, V3 paper, V3 ribbon) {
    // Photorealistic holiday gift box (Item 7.1): textured M_GIFTWRAP woven linen + tartan/gold-foil wrapping paper,
    // crisp overhanging folded lid, satin cross-ribbons, sculpted 4-loop curled ribbon bow, flowing tails & gift tag!
    MeshData m;
    float bev = std::min(size.x, size.y) * (mini(s) ? .08f : .055f);
    // Main wrapped box body
    m.roundBox(M4::translate({0, size.y * .92f, 0}), {size.x, size.y * .92f, size.z}, bev, P(paper, M_GIFTWRAP), 2);
    // Crisp slightly-overhanging separate wrapped gift box lid (adds realistic shadow crease!)
    float lidH = std::max(.016f, size.y * .22f);
    m.roundBox(M4::translate({0, size.y * 2.f - lidH, 0}), {size.x * 1.035f, lidH, size.z * 1.035f}, bev * .8f, P(paper * 1.04f, M_GIFTWRAP), 2);
    // Satin ribbon bands hugging the box & overhanging lid cleanly
    float rwX = std::max(.012f, size.x * .125f), rwZ = std::max(.012f, size.z * .125f);
    m.roundBox(M4::translate({0, size.y, 0}), {rwX, size.y * 1.022f, size.z * 1.048f}, .004f, P(ribbon, M_GLOSSY), 1);
    m.roundBox(M4::translate({0, size.y, 0}), {size.x * 1.048f, size.y * 1.022f, rwZ}, .004f, P(ribbon, M_GLOSSY), 1);
    // Sculpted multi-loop luxury ribbon bow on top (center knot + 4 angled puffed loops + 2 draped curled tails)
    float topY = size.y * 2.025f;
    float bs = std::min(size.x, size.z);
    m.sphere(M4::trs({0, topY + bs * .11f, 0}, {}, {bs * .14f, bs * .11f, bs * .14f}), P(ribbon, M_GLOSSY), 10, 6);
    for (int k = 0; k < 4; k++) {
        float ang = k * PI * .5f + .35f;
        V3 dir{std::cos(ang), 0, std::sin(ang)};
        Q rot = Q::ry(-ang) * Q::rz(.46f);
        m.sphere(M4::trs(dir * (bs * .26f) + V3{0, topY + bs * .14f, 0}, rot, {bs * .28f, bs * .12f, bs * .15f}), P(ribbon, M_GLOSSY), 10, 6);
        m.sphere(M4::trs(dir * (bs * .18f) + V3{0, topY + bs * .20f, 0}, rot * Q::rz(.35f), {bs * .18f, bs * .09f, bs * .11f}), P(ribbon * 1.08f, M_GLOSSY), 8, 5);
    }
    // Two cascading ribbon tails curling softly onto the lid top
    for (int sd = -1; sd <= 1; sd += 2) {
        std::vector<V3> tail = {
            {sd * bs * .06f, topY + bs * .06f, bs * .06f},
            {sd * bs * .28f, topY + bs * .03f, bs * .38f},
            {sd * bs * .44f, topY + bs * .01f, bs * .68f},
        };
        m.tube(tail, {bs * .055f, bs * .065f, bs * .050f}, P(ribbon, M_GLOSSY), 5);
    }
    // Tiny festive cream paper gift tag resting beside the bow
    m.roundBox(M4::trs({bs * .34f, topY + .006f, -bs * .28f}, Q::ry(.45f)), {bs * .16f, .004f, bs * .10f}, .003f, P(rgb(0xf6f0e2), M_CLOTH), 1);
    m.computeBounds(); return m;
}

MeshData star(Style s, float R, V3 c) {
    MeshData m; uint32_t ctr[2];
    for (int f = 0; f < 2; f++) ctr[f] = m.add({0, 0, f ? -R * .25f : R * .25f}, {0, 0, f ? -1.f : 1.f}, P(c, M_GOLD));
    uint32_t base = uint32_t(m.v.size());
    for (int k = 0; k < 10; k++) {
        float a = TAU * k / 10 + PI / 2, rr = (k & 1) ? R * .45f : R;
        m.add({std::cos(a) * rr, std::sin(a) * rr, 0}, normalize(V3{std::cos(a), std::sin(a), .3f}), P(c, M_GOLD));
    }
    for (int k = 0; k < 10; k++) { m.tri(ctr[0], base + k, base + (k + 1) % 10); m.tri(ctr[1], base + (k + 1) % 10, base + k); }
    m.computeBounds(); return m;
}

MeshData campfirePit(Style s, uint32_t seed, float snow) {
    MeshData m; Rng r(seed);
    for (int k = 0; k < 11; k++) {
        float a = TAU * k / 11; MeshData st = rock(s, seed + k, {.12f, .08f, .1f}, snow, M_STONE, snow > 0 ? rgb(0x6a6662) : rgb(0x7a6656));
        m.append(st, M4::trs({std::cos(a) * .42f, .03f, std::sin(a) * .42f}, Q::ry(a)));
    }
    for (int k = 0; k < 4; k++) {
        float a = k * PI / 4 + r.range(-.2f, .2f);
        m.cylinder(M4::trs({std::cos(a) * .25f, .07f, std::sin(a) * .25f}, Q::ry(-a) * Q::rz(PI / 2 - .35f) * Q::rx(0)), .045f, .04f, .5f, P(rgb(0x4a3020), M_BARK), 8);
    }
    m.cylinder(M4::translate({0, .005f, 0}), .32f, .3f, .03f, P(rgb(0x1a1210), M_ROCK), 14);
    m.computeBounds(); return m;
}

static MeshData grandTreeImpl(Style s, uint32_t seed, float H, std::vector<LightOut>* lightsOut, const M4* place, int mode) {
    // mode 0: warm fairy lights, tinsel and baubles; 1: the same with multicolour lights;
    // 2: town tree - dense multicolour bulbs only, white star.
    const bool colour = mode >= 1, dressed = mode < 2;
    MeshData m; Rng r(seed); const bool mn = mini(s);
    const V3 needle = (mn ? rgb(0x24482f) : rgb(0x163d24)) * r.range(.92f, 1.06f);
    const float top = H * .93f;               // leader tip (the star sits above it)
    const float base = H * .05f, R0 = H * (mn ? .34f : .36f);
    const int tiers = mn ? 10 : 13, seg = mn ? 40 : 48, rings = 5;
    m.cylinder(M4{}, H * .03f, H * .02f, H * .2f, P(rgb(0x4b3426), M_BARK), 10);
    struct Tier { float y0, R, h, droop, ph; int lobes; };
    std::vector<Tier> T;
    auto lobeAt = [&](const Tier& t, float a, int ti) {
        return mn ? (.88f + .12f * noise1(a * t.lobes / TAU * 2.f + t.ph, seed + ti)) : (.86f + .14f * std::pow(std::fabs(std::cos(a * t.lobes * .5f + t.ph)), 3.f));
    };
    for (int t = 0; t < tiers; t++) {
        float u = t / float(tiers - 1);
        Tier q; q.y0 = mix(base, top - H * .1f, std::pow(u, .95f)); q.R = R0 * (1 - u * .9f) * r.range(.95f, 1.04f);
        q.h = (top - base) / tiers * 1.8f; q.droop = q.R * (mn ? .1f : .16f); q.lobes = mn ? 14 + r.below(4) : 9 + r.below(3); q.ph = r.range(0, TAU);
        T.push_back(q);
        uint32_t b = uint32_t(m.v.size());
        for (int k = 0; k <= rings; k++) {
            float f = k / float(rings);
            for (int j = 0; j <= seg; j++) {
                float a = TAU * j / seg, rr = q.R * f * lobeAt(q, a, t);
                float y = q.y0 + q.h * std::pow(1 - f, 1.25f) - q.droop * f * f;
                m.add({std::cos(a) * rr, y, std::sin(a) * rr}, normalize(V3{std::cos(a) * q.h * .9f, q.R, std::sin(a) * q.h * .9f}), P(needle, M_NEEDLES));
            }
        }
        for (int k = 0; k < rings; k++) for (int j = 0; j < seg; j++) { uint32_t a = b + k * (seg + 1) + j, c = a + seg + 1; m.quad(a, a + 1, c + 1, c); }
        uint32_t ub = uint32_t(m.v.size());
        for (int k = 0; k <= 1; k++) for (int j = 0; j <= seg; j++) {
            float a = TAU * j / seg, rr = k ? H * .03f : q.R * lobeAt(q, a, t);
            float y = k ? q.y0 + q.h * .25f : q.y0 - q.droop;
            m.add({std::cos(a) * rr, y, std::sin(a) * rr}, {std::cos(a) * .3f, -1, std::sin(a) * .3f}, P(needle * .5f, M_NEEDLES));
        }
        for (int j = 0; j < seg; j++) m.quad(ub + j, ub + seg + 1 + j, ub + seg + 2 + j, ub + j + 1);
    }
    // Outer envelope radius by height (for garlands), sampled from the tier surfaces.
    const int NB = 96; std::vector<float> env(NB, 0.f);
    for (auto& q : T) for (int k = 0; k <= 20; k++) {
        float f = k / 20.f, y = q.y0 + q.h * std::pow(1 - f, 1.25f) - q.droop * f * f;
        int bi = std::min(std::max(int(y / top * NB), 0), NB - 1); env[size_t(bi)] = std::max(env[size_t(bi)], q.R * f * .9f);
    }
    for (int i = NB - 2; i >= 0; i--) env[size_t(i)] = std::max(env[size_t(i)], env[size_t(i) + 1]);
    auto envAt = [&](float y) { return env[size_t(std::min(std::max(int(y / top * NB), 0), NB - 1))]; };
    // A point on the outer part of a random tier (bulbs and baubles hang there).
    auto onBough = [&](Rng& q, float f0) {
        int t = std::min(tiers - 1, int(std::pow(q.uni(), 1.3f) * tiers));
        const Tier& c = T[size_t(t)]; float f = q.range(f0, 1.f), a = q.range(0, TAU);
        float y = c.y0 + c.h * std::pow(1 - f, 1.25f) - c.droop * f * f, rr = c.R * f * lobeAt(c, a, t);
        return V3{std::cos(a) * rr, y, std::sin(a) * rr};
    };
    // Tinsel garlands draped in swags round the tree, gold / red / silver: two twisted strands read as tinsel rope.
    if (dressed) {
        const V3 tc[] = {rgb(0xe0b84a), rgb(0xc0161e), rgb(0xd8dce6), rgb(0xe0b84a)};
        const uint8_t tm[] = {M_GOLD, M_GLASSORN, M_STEEL, M_GOLD};
        int bands = mn ? 5 : 7;
        for (int b = 0; b < bands; b++) {
            float yb = mix(H * .16f, top * .86f, (b + .5f) / bands) + r.range(-.02f, .02f) * H;
            int swags = std::max(4, int(envAt(yb) / H * 26)); float tilt = r.range(-.06f, .06f) * H, ph = r.range(0, TAU);
            std::vector<V3> path;
            int per = 24, steps = swags * per;
            for (int k = 0; k <= steps; k++) {
                float a = ph + TAU * k / steps, w = float(k % per) / per;
                float y = yb + tilt * std::sin(a - ph) - H * .028f * std::sin(PI * w);
                float rr = envAt(y) * 1.04f + H * .006f;
                path.push_back({std::cos(a) * rr, y, std::sin(a) * rr});
            }
            float sr = H * (mn ? .0075f : .0048f), off = sr * 1.1f;
            for (int strand = 0; strand < 2; strand++) {
                std::vector<V3> pts; std::vector<float> rad;
                for (size_t k = 0; k < path.size(); k++) {
                    V3 tg = normalize(path[std::min(k + 1, path.size() - 1)] - path[k > 0 ? k - 1 : 0]);
                    V3 B = normalize(cross(tg, V3{0, 1, 0})), U = cross(B, tg);
                    float th = k * 1.4f + strand * PI;
                    pts.push_back(path[k] + (B * std::cos(th) + U * std::sin(th)) * off);
                    rad.push_back(sr * r.range(.75f, 1.25f));
                }
                m.tube(pts, rad, P(tc[b % 4] * (strand ? .85f : 1.f), tm[b % 4]), mn ? 5 : 6);
            }
        }
    }
    // Baubles.
    if (dressed) {
        const V3 bc[] = {rgb(0xb3121b), rgb(0x1f7a3a), rgb(0xd9b13b), rgb(0xd8dce4), rgb(0xc8202e)};
        Rng q(seed + 11u); int n = int(H * (mn ? 16 : 26));
        for (int k = 0; k < n; k++) {
            V3 p = onBough(q, .78f); float br = H * q.range(.012f, .02f) * (mn ? 1.3f : 1.f);
            V3 out = normalize(V3{p.x, 0, p.z});
            m.sphere(M4::trs(p + out * br * .6f - V3{0, br * .9f, 0}, {}, V3{1, 1, 1} * br), P(bc[q.below(5)], mn ? M_GLOSSY : M_GLASSORN), 10, 7);
        }
    }
    // Fairy lights all over (warm white with a few amber).
    {
        Rng q(seed + 23u); int n = int(H * (mn ? 90 : 210) * (dressed ? 1.f : .8f));
        for (int k = 0; k < n; k++) {
            V3 p = onBough(q, dressed ? .5f : .35f);
            V3 col = V3{1.75f, 1.15f, .5f} * q.range(.85f, 1.1f);
            if (q.uni() < .15f) col = V3{1.7f, .8f, .3f};
            if (colour) {
                const V3 pal[] = {{1.8f, .2f, .15f}, {.25f, 1.5f, .35f}, {.3f, .6f, 1.9f}, {1.8f, 1.3f, .35f}, {1.6f, .5f, 1.3f}, {.3f, 1.4f, 1.5f}};
                col = pal[q.below(6)];
            }
            m.sphere(M4::trs(p + V3{0, H * .003f, 0}, {}, V3{1, 1, 1} * (H * (mn ? .0065f : .0045f))), P(col * (dressed ? .55f : .36f), M_LAMP), 5, 3);
        }
    }
    // Star: two crossed stars so it reads from any side, with a glowing core.
    float sr = H * .075f; V3 sp{0, top + sr * .7f, 0};
    MeshData st = star(s, sr, dressed ? rgb(0xf6d36b) : rgb(0xf4f2ea));
    m.append(st, M4::translate(sp)); m.append(st, M4::trs(sp, Q::ry(PI / 2)));
    m.sphere(M4::trs(sp, {}, V3{1, 1, 1} * sr * .32f), P((dressed ? V3{1.6f, 1.25f, .6f} : V3{1.7f, 1.7f, 1.6f}) * .6f, M_LAMP), 10, 8);
    m.cylinder(M4::translate({0, top - H * .02f, 0}), H * .006f, H * .004f, sr * .4f + H * .02f, P(rgb(0xd9b13b), M_GOLD), 6);
    // Glow on the ground and the boughs.
    pushLight(lightsOut, place, {0, H * .25f, R0 * 1.1f}, V3{1.6f, 1.0f, .45f} * .9f, H * 1.6f, .1f);
    pushLight(lightsOut, place, {R0 * .9f, H * .55f, R0 * .3f}, V3{1.6f, 1.0f, .45f} * .5f, H * 1.3f, .1f);
    pushLight(lightsOut, place, {-R0 * .9f, H * .45f, R0 * .3f}, V3{1.6f, 1.0f, .45f} * .5f, H * 1.3f, .1f);
    pushLight(lightsOut, place, sp + V3{0, 0, sr}, V3{1.8f, 1.5f, .8f} * .6f, H * .8f, 0);
    m.computeBounds(); return m;
}
MeshData grandTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights, const M4* place) { return grandTreeImpl(s, seed, H, lights, place, 0); }
MeshData grandTreeColour(Style s, uint32_t seed, float H, std::vector<LightOut>* lights, const M4* place) { return grandTreeImpl(s, seed, H, lights, place, 1); }
MeshData townTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights, const M4* place) { return grandTreeImpl(s, seed, H, lights, place, 2); }

MeshData heroChristmasTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights, const M4* place, float snowDust) {
    // Rich photorealistic holiday tree: lush multicolor + warm-white blinking/flashing lights (M_BLINKLAMP),
    // heavy glass baubles, twisted gold/red/silver tinsel swags, fresh snow dusting on upper boughs & golden star.
    MeshData m = grandTreeImpl(s, seed, H, lights, place, 1);
    // Switch all fairy bulbs (except the steady star core at the very tip) to dynamic blinking/sparkling M_BLINKLAMP!
    const float starY = H * 0.94f;
    for (auto& v : m.v) {
        if (v.c[3] == M_LAMP && v.p[1] < starY) v.c[3] = M_BLINKLAMP;
    }
    // Add an extra layer of warm-white twinkling sparkle bulbs & festive ruby/gold ribbon ornaments.
    Rng q(seed + 777u);
    int extraBulbs = int(H * (mini(s) ? 38 : 85));
    for (int k = 0; k < extraBulbs; k++) {
        float f = q.range(0.12f, 0.90f);
        float rad = (H * 0.27f) * (1.0f - f * 0.88f) * q.range(0.86f, 1.08f);
        float a = q.range(0, TAU);
        V3 p{std::cos(a) * rad, H * f, std::sin(a) * rad};
        V3 c = (k % 3 == 0) ? V3{1.85f, 1.45f, 0.72f} : (k % 3 == 1) ? V3{1.85f, 0.25f, 0.20f} : V3{0.30f, 1.60f, 0.45f};
        m.sphere(M4::trs(p, {}, V3{1, 1, 1} * (H * (mini(s) ? 0.0075f : 0.0052f))), P(c * 0.60f, M_BLINKLAMP), 5, 3);
    }
    // Dust upward-facing outer bough tips with realistic fresh snow while preserving rich dark evergreen needles
    // (low snowDust ~0.2 gives crisp green tree with light frosted tips; high snowDust ~0.8 gives heavy lakeside snow).
    if (snowDust > 0.01f) {
        for (auto& v : m.v) {
            if (v.c[3] != M_NEEDLES) continue;
            float nrmY = v.n[1];
            float n = .5f + .5f * noise2(v.p[0] * 3.8f + seed, v.p[2] * 3.8f - v.p[1] * 1.4f, seed + 19u);
            float thresh = mix(0.96f, 0.50f, snowDust);
            if (nrmY > thresh && n > mix(0.68f, 0.22f, snowDust)) {
                v.c[0] = toSrgb8(SNOW.x); v.c[1] = toSrgb8(SNOW.y); v.c[2] = toSrgb8(SNOW.z); v.c[3] = M_SNOW;
            }
        }
    }
    m.computeBounds();
    return m;
}

MeshData joshuaTree(Style s, uint32_t seed, float h) {
    MeshData m; Rng r(seed); const bool mn = mini(s);
    V3 bark = rgb(0x5a4a3c), leaf = rgb(0x5a6a3a);
    std::function<void(V3, V3, float, int)> limb = [&](V3 a, V3 dir, float len, int depth) {
        std::vector<V3> pts; std::vector<float> rr; V3 p = a, d = dir;
        for (int k = 0; k <= 4; k++) {
            pts.push_back(p); rr.push_back(h * (.05f - .008f * (3 - depth)) * (1 - .15f * k / 4.f));
            d = normalize(d + V3{r.range(-.18f, .18f), .12f, r.range(-.18f, .18f)}); p = p + d * (len / 4);
        }
        m.tube(pts, rr, P(bark * r.range(.85f, 1.1f), mn ? M_FELT : M_BARK), mn ? 6 : 8);
        if (depth == 0 || r.uni() < .2f) {
            // Spiky leaf rosette at the tip.
            V3 tip = pts.back();
            for (int k = 0; k < (mn ? 22 : 40); k++) {
                V3 dd = normalize(V3{r.range(-1, 1), r.range(-.3f, 1.2f), r.range(-1, 1)});
                float c = clamp(dd.y, -1.f, 1.f); V3 ax = cross(V3{0, 1, 0}, dd);
                Q q = length(ax) < 1e-4f ? Q{} : Q::axis(ax, std::acos(c));
                m.cone(M4::trs(tip, q), h * .012f, h * r.range(.09f, .14f), P(leaf * r.range(.8f, 1.2f), M_NEEDLES), 3);
            }
            return;
        }
        int n = 2 + r.below(2);
        for (int k = 0; k < n; k++) limb(pts.back(), normalize(dir + V3{r.range(-1.1f, 1.1f), r.range(.1f, .7f), r.range(-1.1f, 1.1f)}), len * .7f, depth - 1);
    };
    limb({0, 0, 0}, {0, 1, 0}, h * .42f, 3);
    m.computeBounds(); return m;
}

MeshData lighthouse(Style s, std::vector<LightOut>* lights, const M4* place) {
    MeshData m; const bool mn = mini(s);
    V3 brick = rgb(0xd2a862), trim = rgb(0xe8e2d4), iron = rgb(0x1e2224);
    // Octagonal tower on a plinth, gallery, lamp room and dome (Split Rock style).
    m.cylinder(M4{}, 2.6f, 2.5f, .8f, P(rgb(0x8a8078), M_STONE), 8);
    m.cylinder(M4::translate({0, .8f, 0}), 2.1f, 1.9f, 8.4f, P(brick, M_BRICK), 8);
    for (int k = 0; k < 3; k++) m.box(M4::trs({0, 3.f + k * 2.2f, 1.9f}, Q::ry(PI / 8)), {.18f, .35f, .05f}, P(rgb(0xffc77a), M_WINDOW));
    m.cylinder(M4::translate({0, 9.2f, 0}), 2.5f, 2.5f, .25f, P(trim, M_PAINT), 8);
    for (int k = 0; k < 16; k++) { float a = TAU * k / 16; m.cylinder(M4::translate({std::cos(a) * 2.35f, 9.45f, std::sin(a) * 2.35f}), .03f, .03f, .9f, P(iron, M_METAL), 4, false); }
    m.torus(M4::translate({0, 10.3f, 0}), 2.35f, .04f, P(iron, M_METAL), 24, 4);
    m.cylinder(M4::translate({0, 9.45f, 0}), 1.35f, 1.35f, 1.7f, P(rgb(0xfff0c0), M_LAMP), 8);
    for (int k = 0; k < 8; k++) { float a = TAU * k / 8 + PI / 8; m.box(M4::trs({std::cos(a) * 1.38f, 10.3f, std::sin(a) * 1.38f}, Q::ry(-a)), {.04f, .85f, .04f}, P(iron, M_METAL)); }
    m.cone(M4::translate({0, 11.15f, 0}), 1.6f, 1.2f, P(iron, M_METAL), 8);
    m.sphere(M4::trs({0, 12.4f, 0}, {}, V3{1, 1, 1} * .18f), P(iron, M_METAL), 8, 6);
    // Christmas lights round the gallery and down the tower.
    for (int k = 0; k < (mn ? 24 : 40); k++) {
        float a = TAU * k / (mn ? 24 : 40);
        const V3 pal[] = {{1.8f, .25f, .15f}, {.25f, 1.5f, .35f}, {1.8f, 1.3f, .35f}, {.3f, .6f, 1.9f}};
        m.sphere(M4::trs({std::cos(a) * 2.5f, 9.15f, std::sin(a) * 2.5f}, {}, V3{1, 1, 1} * (mn ? .09f : .07f)), P(pal[k % 4] * .55f, M_LAMP), 5, 3);
    }
    pushLight(lights, place, {0, 10.2f, 0}, V3{2.4f, 2.0f, 1.2f}, 30, 0);
    pushLight(lights, place, {0, 9.2f, 3}, V3{1.5f, 1.0f, .5f} * .6f, 9, .05f);
    m.computeBounds(); return m;
}

MeshData presentPile(Style s, uint32_t seed, float R, int count) {
    MeshData m; Rng r(seed);
    const V3 paper[] = {rgb(0xb3121b), rgb(0x1f6a3a), rgb(0xc8202e), rgb(0x2a7a44), rgb(0xd8c8a8), rgb(0x8a1a2a), rgb(0xc89a3a)};
    const V3 ribbon[] = {rgb(0xe0b84a), rgb(0xc0161e), rgb(0xe8e2d8), rgb(0x1f6a3a)};
    std::vector<std::pair<V3, V3>> placed;  // centre, half size
    for (int k = 0, tries = 0; k < count && tries < count * 30; tries++) {
        V3 h{r.range(.1f, .26f), r.range(.08f, .2f), r.range(.1f, .22f)};
        // Most of the heap is in front of the tree (local +z faces the camera).
        float a = r.uni() < .8f ? PI * .5f + r.range(-1.45f, 1.45f) : r.range(0, TAU), d = r.range(R * .3f, R * 1.3f);
        V3 c{std::cos(a) * d, 0, std::sin(a) * d};
        float y = 0;
        bool ok = true;
        for (auto& p : placed) {
            if (std::fabs(c.x - p.first.x) < h.x + p.second.x && std::fabs(c.z - p.first.z) < h.z + p.second.z) {
                // Stack small boxes on bigger ones, otherwise reject the overlap.
                if (p.first.y == 0 && h.x < p.second.x * .9f && h.z < p.second.z * .9f && r.uni() < .5f) y = std::max(y, p.second.y * 2 + .02f);
                else { ok = false; break; }
            }
        }
        if (!ok) continue;
        MeshData g = giftBox(s, h, paper[r.below(7)], ribbon[r.below(4)]);
        m.append(g, M4::trs({c.x, y, c.z}, Q::ry(r.range(-.4f, .4f))));
        placed.push_back({{c.x, y, c.z}, h}); k++;
    }
    m.computeBounds(); return m;
}

MeshData brushTuft(Style s, uint32_t seed, float h, V3 color) {
    MeshData m; Rng r(seed); int n = mini(s) ? 22 : 44;
    for (int k = 0; k < n; k++) {
        float a = r.range(0, TAU), lean = r.range(.05f, .7f), hh = h * r.range(.5f, 1.f);
        V3 c = color * r.range(.7f, 1.25f);
        m.cone(M4::trs({std::cos(a) * h * .12f * r.uni(), 0, std::sin(a) * h * .12f * r.uni()}, Q::ry(-a) * Q::rz(lean)), h * (mini(s) ? .04f : .028f), hh, P(c, M_FELT), 4);
    }
    m.computeBounds(); return m;
}

// ----------------------------------------------------------------------- vehicles
MeshData toboggan(Style s, V3 c, bool highDetail) {
    MeshData m;
    const V3 ash = rgb(0xc89a62), oak = rgb(0x5a3a20), brass = rgb(0xe0b844), steel = rgb(0xc4cbd4);
    // Five steam-bent deck slats (alternating crimson/varnished ash on Ultra-High for authentic heirloom toboggan craftsmanship).
    for (int k = 0; k < 5; k++) {
        V3 sc = highDetail ? ((k == 0 || k == 4 || k == 2) ? c : ash) : c * (k & 1 ? .9f : 1.f);
        uint8_t smat = (highDetail && (k == 1 || k == 3)) ? M_BENCHWOOD : M_WOOD;
        m.roundBox(M4::translate({-.18f + k * .09f, .05f, 0}), {.041f, .013f, .60f}, .008f, P(sc, smat), highDetail ? 2 : 1);
    }
    // Steam-bent curled front hood seamlessly continuing all 5 slats.
    std::vector<V3> curl;
    for (int k = 0; k <= (highDetail ? 14 : 8); k++) {
        float a = k / float(highDetail ? 14 : 8) * PI * .92f;
        curl.push_back({0, .05f + (1 - std::cos(a)) * .145f, .60f + std::sin(a) * .145f});
    }
    for (int k = -2; k <= 2; k++) {
        std::vector<V3> p = curl;
        for (auto& q : p) q.x = k * .09f;
        V3 sc = highDetail ? ((k == -2 || k == 2 || k == 0) ? c : ash) : c;
        m.tube(p, std::vector<float>(p.size(), .029f), P(sc, M_WOOD), highDetail ? 7 : 5);
    }
    // Transverse hardwood cross-cleats bolted across all 5 slats + top hood dowel crossbar!
    for (float cz : {-.50f, -.16f, .18f, .50f}) {
        m.roundBox(M4::translate({0, .068f, cz}), {.218f, .012f, .022f}, .005f, P(oak, M_BENCHWOOD), 1);
    }
    // Top hood reinforcement dowel & side cheek brackets locking the curled front together.
    V3 hoodTop = curl.back();
    m.cylinder(M4::trs({-.225f, hoodTop.y, hoodTop.z}, Q::rz(-PI / 2)), .018f, .018f, .45f, P(oak, M_BENCHWOOD), 10);

    // Side hand-rails PHYSICALLY CONNECTED to the sled deck via 4 vertical stanchion posts + curved front/aft knees!
    for (int sd = -1; sd <= 1; sd += 2) {
        const float rx = sd * .20f;
        // Continuous side rail + curved front & rear turn-downs anchored directly into the end cross-cleats.
        std::vector<V3> rail = {
            {rx, .064f, -.56f},
            {rx, .106f, -.48f},
            {rx, .108f,  .00f},
            {rx, .106f,  .48f},
            {rx, .066f,  .56f},
        };
        m.tube(rail, std::vector<float>(rail.size(), .016f), P(oak, M_BENCHWOOD), highDetail ? 8 : 6);
        // Four solid vertical stanchions rising from inside the outer slat & cross-cleat up into the side rail!
        for (float sz : {-.46f, -.16f, .18f, .46f}) {
            m.cylinder(M4::translate({rx, .048f, sz}), .014f, .013f, .064f, P(oak, M_BENCHWOOD), 8);
            m.cylinder(M4::translate({rx, .072f, sz}), .016f, .016f, .014f, P(brass, M_GOLD), 8);
        }
    }

    if (highDetail) {
        // Ultra-High sled craftsmanship: polished steel runner strips underneath, brass cleat rivets,
        // brass hood end-caps & tow-rope grommet rings, quilted plaid wool seat pad with leather straps, and holly sprig!
        for (int k : {-2, 0, 2}) {
            m.box(M4::translate({k * .09f, .035f, -.02f}), {.018f, .004f, .58f}, P(steel, M_STEEL));
        }
        for (float cz : {-.50f, -.16f, .18f, .50f}) {
            for (int k = -2; k <= 2; k++)
                m.sphere(M4::trs({k * .09f, .081f, cz}, {}, {.007f, .004f, .007f}), P(brass, M_GOLD), 6, 4);
        }
        for (int sd = -1; sd <= 1; sd += 2) {
            m.cylinder(M4::trs({sd * .228f, hoodTop.y, hoodTop.z}, Q::rz(-PI / 2)), .021f, .021f, .012f, P(brass, M_GOLD), 10);
            m.torus(M4::trs({sd * .215f, hoodTop.y - .015f, hoodTop.z + .025f}, Q::ry(PI / 2)), .020f, .005f, P(brass, M_GOLD), 10, 5);
        }
        // Quilted forest-green & crimson padded wool cushion strapped to the deck
        m.roundBox(M4::translate({0, .080f, -.16f}), {.168f, .018f, .29f}, .012f, P(rgb(0x1d5c36), M_KNIT), 2);
        for (int q = -2; q <= 2; q++) {
            m.roundBox(M4::translate({0, .097f, -.16f + q * .10f}), {.164f, .004f, .016f}, .003f, P(rgb(0xb81c24), M_KNIT), 1);
        }
        for (float sz : {-.36f, .04f}) {
            m.box(M4::translate({0, .082f, sz}), {.178f, .019f, .014f}, P(rgb(0x2e1c12), M_LEATHER));
            m.box(M4::translate({.12f, .099f, sz}), {.014f, .005f, .018f}, P(brass, M_GOLD));
        }
        // Festive pine & winterberry accent on center of front hood crossbar
        m.sphere(M4::trs({0, hoodTop.y + .018f, hoodTop.z + .018f}, {}, {.055f, .022f, .026f}), P(rgb(0x1e522c), M_NEEDLES), 8, 5);
        for (int b = -1; b <= 1; b++)
            m.sphere(M4::trs({b * .018f, hoodTop.y + .028f, hoodTop.z + .032f}, {}, V3{1, 1, 1} * .009f), P(rgb(0xd41a22), M_GLOSSY), 6, 4);
    }
    m.computeBounds(); return m;
}

MeshData cutter(Style s, V3 body, V3 trim, bool highDetail) {
    MeshData m;
    // Runners + full-height stanchions & cross-bolsters solidly connecting both runners to the cutter hull!
    for (int sd = -1; sd <= 1; sd += 2) {
        std::vector<V3> run;
        for (int k = 0; k <= 14; k++) {
            float u = k / 14.f, z = mix(-1.12f, 1.32f, u);
            float y = .04f + (u > .78f ? std::pow((u - .78f) / .22f, 2.f) * .48f : 0.f);
            run.push_back({sd * .45f, y, z});
        }
        run.push_back({sd * .45f, .56f, 1.14f});
        m.tube(run, std::vector<float>(run.size(), .026f), P(trim, M_GOLD), highDetail ? 8 : 6);
        // Stanchions reach y = 0.48 m right into the cutter body floor (zero air gap!) + longitudinal tie bar.
        for (int k = 0; k < 3; k++) {
            float sz = -.80f + k * .65f;
            m.cylinder(M4::translate({sd * .45f, .04f, sz}), .021f, .021f, .44f, P(trim, M_GOLD), 8);
            if (highDetail) {
                std::vector<V3> scroll = {{sd * .45f, .10f, sz - .14f}, {sd * .46f, .26f, sz}, {sd * .44f, .42f, sz + .12f}};
                m.tube(scroll, {.014f, .014f, .014f}, P(trim, M_GOLD), 6);
            }
        }
        m.cylinder(M4::trs({sd * .45f, .30f, -.85f}, Q::rx(PI / 2)), .015f, .015f, 1.55f, P(trim, M_GOLD), 6);
    }
    for (float cz : {-.80f, -.15f, .50f})
        m.cylinder(M4::trs({-.45f, .30f, cz}, Q::rz(-PI / 2)), .016f, .016f, .90f, P(trim, M_GOLD), 6);

    // Body: curved tub (uses embossed lacquer filigree M_SLEIGH on Ultra-High!).
    const uint8_t bodyMat = highDetail ? M_SLEIGH : M_PAINT;
    m.roundBox(M4::translate({0, .42f, -.15f}), {.48f, .06f, .72f}, .03f, P(rgb(0x3a2416), M_BENCHWOOD), 1);
    m.roundBox(M4::translate({0, .55f, -.15f}), {.52f, .22f, .75f}, .12f, P(body, bodyMat), 3);
    m.roundBox(M4::trs({0, .82f, -.78f}, Q::rx(-.25f)), {.52f, .28f, .1f}, .08f, P(body, bodyMat), 3);
    m.roundBox(M4::trs({0, .72f, .62f}, Q::rx(.5f)), {.5f, .2f, .06f}, .05f, P(body, bodyMat), 3);
    m.roundBox(M4::translate({0, .8f, -.35f}), {.46f, .07f, .3f}, .06f, P(rgb(0x421828), M_CLOTH), 2);
    m.torus(M4::trs({0, .78f, -.15f}, {}, {1.f, 1, 1.45f}), .52f, .02f, P(trim, M_GOLD), 28, 6);
    if (highDetail) {
        // Tufted velvet backrest + warm forest-green plaid wool lap robe + twin brass side carriage lanterns!
        m.roundBox(M4::trs({0, .96f, -.66f}, Q::rx(-.22f)), {.45f, .15f, .065f}, .045f, P(rgb(0x4a1626), M_CLOTH), 2);
        for (int b = -2; b <= 2; b++)
            m.sphere(M4::trs({b * .15f, .97f, -.59f}, {}, V3{1, 1, 1} * .014f), P(trim, M_GOLD), 6, 4);
        m.roundBox(M4::trs({0, .74f, .02f}, Q::rx(.35f)), {.44f, .035f, .22f}, .025f, P(rgb(0x1c5432), M_KNIT), 2);
        m.cylinder(M4::trs({-.48f, .92f, .72f}, Q::rz(-PI / 2)), .020f, .020f, .96f, P(trim, M_GOLD), 8);
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 lp{sd * .54f, .92f, .52f};
            m.cylinder(M4::translate(lp + V3{0, -.12f, 0}), .012f, .012f, .12f, P(trim, M_GOLD), 6);
            m.cylinder(M4::translate(lp), .048f, .056f, .12f, P(V3{1.8f, 1.32f, .54f}, M_LAMP), 8);
            m.cone(M4::translate(lp + V3{0, .12f, 0}), .068f, .055f, P(trim, M_GOLD), 8);
        }
    }
    // Shafts.
    for (int sd = -1; sd <= 1; sd += 2) m.cylinder(M4::trs({sd * .35f, .55f, .7f}, Q::rx(PI / 2 - .05f)), .025f, .02f, 2.4f, P(rgb(0x3a2a1a), M_WOOD), 6);
    m.computeBounds(); return m;
}

MeshData santaSleigh(Style s) {
    // Photorealistic Victorian Santa's Sleigh (Item 7.5): lacquered crimson wood & embossed 24k gold-leaf filigree
    // panels (M_SLEIGH), ornate swan-neck curled gilded brass runners & scrollwork struts, tufted burgundy velvet seat,
    // twin glowing brass carriage lanterns, evergreen side garland & overflowing wrapped-gift toy sack!
    MeshData m;
    const V3 crimson = rgb(0xa8161e), gold = rgb(0xe4ba48), velvet = rgb(0x52121e), woodDark = rgb(0x3a2416);

    // Ornate swan-neck curled gilded brass runners with decorative S-scroll struts
    for (int sd = -1; sd <= 1; sd += 2) {
        std::vector<V3> run;
        for (int k = 0; k <= 18; k++) {
            float u = k / 18.f;
            float z = mix(-1.22f, 1.48f, u);
            float y = .04f;
            if (u > .72f) {
                float c = (u - .72f) / .28f;
                y = .04f + c * c * .58f;
                z -= std::max(0.f, c - .70f) * .55f;  // graceful spiral swan-neck curl at tip!
            }
            run.push_back({sd * .48f, y, z});
        }
        m.tube(run, std::vector<float>(run.size(), .028f), P(gold, M_GOLD), 8);
        // Sculpted gilded brass curl finial at front runner tip
        m.torus(M4::trs({sd * .48f, .60f, 1.30f}, Q::ry(PI / 2)), .055f, .018f, P(gold, M_GOLD), 12, 6);
        // Four curved brass scroll stanchions connecting runner to sleigh bed
        for (int k = 0; k < 4; k++) {
            float sz = -.92f + k * .62f;
            std::vector<V3> st = {
                {sd * .48f, .05f, sz},
                {sd * .50f, .24f, sz + .06f},
                {sd * .46f, .44f, sz - .02f},
            };
            m.tube(st, {.022f, .018f, .022f}, P(gold, M_GOLD), 6);
        }
        // Horizontal brass undercarriage tie bar
        m.cylinder(M4::trs({sd * .48f, .34f, -1.0f}, Q::rx(PI / 2)), .016f, .016f, 2.15f, P(gold, M_GOLD), 8);
    }
    // Cross-braces tying left & right runners
    for (float cz : {-.90f, -.10f, .70f})
        m.cylinder(M4::trs({-.48f, .34f, cz}, Q::rz(-PI / 2)), .016f, .016f, .96f, P(gold, M_GOLD), 8);

    // Sculpted Victorian sleigh hull — textured M_SLEIGH crimson lacquer & 24k gold filigree panels!
    // Solid wooden under-deck & contoured lower body tub
    m.roundBox(M4::translate({0, .46f, -.10f}), {.50f, .10f, .92f}, .05f, P(woodDark, M_BENCHWOOD), 2);
    // Left & right high-profile curved swan-neck sleigh side panels (M_SLEIGH texture!)
    for (int sd = -1; sd <= 1; sd += 2) {
        m.roundBox(M4::translate({sd * .50f, .72f, -.16f}), {.055f, .28f, .86f}, .035f, P(crimson, M_SLEIGH), 2);
        // Swooping elevated rear wing-flare & high front dashboard flare
        m.roundBox(M4::trs({sd * .51f, .96f, -.86f}, Q::rx(-.32f)), {.052f, .26f, .34f}, .04f, P(crimson, M_SLEIGH), 2);
        m.roundBox(M4::trs({sd * .51f, .86f,  .66f}, Q::rx( .42f)), {.050f, .24f, .28f}, .04f, P(crimson, M_SLEIGH), 2);
        // Gilded Victorian curved top molding rail sweeping from back crest to front dashboard
        std::vector<V3> rail = {
            {sd * .53f, 1.18f, -1.04f},
            {sd * .53f, 1.02f, -.62f},
            {sd * .53f,  .96f, -.05f},
            {sd * .53f, 1.06f,  .62f},
            {sd * .53f, 1.00f,  .88f},
        };
        m.tube(rail, std::vector<float>(rail.size(), .024f), P(gold, M_GOLD), 8);
        // Festive pine garland with tiny holly berries draped along the outer sleigh side panel
        std::vector<V3> gar = {
            {sd * .565f, .94f, -.72f},
            {sd * .575f, .80f, -.16f},
            {sd * .565f, .92f,  .46f},
        };
        m.tube(gar, {.034f, .042f, .034f}, P(rgb(0x1b4d2c), M_NEEDLES), 6);
        for (int b = 0; b < 5; b++) {
            float u = (b + .5f) / 5.f;
            V3 bp = mix(gar[0], gar[2], u); bp.y -= .10f * std::sin(PI * u);
            m.sphere(M4::trs(bp + V3{sd * .028f, 0, 0}, {}, V3{1, 1, 1} * .018f), P(b & 1 ? rgb(0xd41a24) : gold, M_GLOSSY), 6, 4);
        }
        // Glowing brass Victorian carriage lantern mounted on front pillar!
        V3 lp{sd * .54f, 1.12f, .76f};
        m.cylinder(M4::translate(lp + V3{0, -.14f, 0}), .014f, .014f, .14f, P(gold, M_GOLD), 6);
        m.cylinder(M4::translate(lp), .058f, .068f, .14f, P(V3{1.8f, 1.35f, .55f}, M_LAMP), 8);
        m.cone(M4::translate(lp + V3{0, .14f, 0}), .082f, .065f, P(gold, M_GOLD), 8);
    }
    // Sweeping lacquered rear transom backrest & curved front dashboard (M_SLEIGH texture!)
    m.roundBox(M4::trs({0, .92f, -.98f}, Q::rx(-.26f)), {.52f, .34f, .065f}, .045f, P(crimson, M_SLEIGH), 3);
    m.roundBox(M4::trs({0, .82f,  .74f}, Q::rx( .46f)), {.51f, .28f, .055f}, .04f, P(crimson, M_SLEIGH), 3);
    m.cylinder(M4::trs({-.52f, 1.04f,  .88f}, Q::rz(-PI / 2)), .028f, .028f, 1.04f, P(gold, M_GOLD), 10);
    m.cylinder(M4::trs({-.52f, 1.24f, -1.06f}, Q::rz(-PI / 2)), .028f, .028f, 1.04f, P(gold, M_GOLD), 10);

    // Plush tufted burgundy velvet seat & rolled ergonomic backrest cushion with brass buttons
    m.roundBox(M4::translate({0, .64f, -.22f}), {.45f, .10f, .32f}, .07f, P(velvet, M_CLOTH), 2);
    m.roundBox(M4::trs({0, .88f, -.52f}, Q::rx(-.18f)), {.44f, .16f, .08f}, .06f, P(velvet, M_CLOTH), 2);
    for (int k = -2; k <= 2; k++)
        m.sphere(M4::trs({k * .15f, .90f, -.44f}, {}, V3{1, 1, 1} * .016f), P(gold, M_GOLD), 6, 4);

    // Wooden harness shafts
    for (int sd = -1; sd <= 1; sd += 2)
        m.cylinder(M4::trs({sd * .36f, .54f, .78f}, Q::rx(PI / 2 - .05f)), .024f, .020f, 2.35f, P(woodDark, M_WOOD), 6);

    // Overflowing textured burlap/velvet toy sack packed with photorealistic M_GIFTWRAP presents!
    m.sphere(M4::trs({0, 1.02f, -.74f}, {}, {.44f, .44f, .34f}), P(rgb(0x8a5430), M_CLOTH), 18, 12);
    m.torus(M4::translate({0, 1.30f, -.74f}), .24f, .032f, P(gold, M_GOLD), 16, 6);
    m.append(giftBox(s, {.14f, .11f, .13f}, rgb(0x1f6e3c), rgb(0xe4b842)), M4::trs({.20f, 1.22f, -.66f}, Q::ry(.42f) * Q::rz(-.15f)));
    m.append(giftBox(s, {.12f, .13f, .11f}, rgb(0x245698), rgb(0xf4efe2)), M4::trs({-.19f, 1.26f, -.74f}, Q::ry(-.34f) * Q::rz(.18f)));
    m.append(giftBox(s, {.11f, .10f, .11f}, rgb(0xb81a24), rgb(0xe8bc44)), M4::trs({.01f, 1.32f, -.78f}, Q::ry(.18f) * Q::rx(.14f)));
    m.computeBounds(); return m;
}

MeshData locomotive(Style s, V3 body) {
    MeshData m; V3 black = rgb(0x18191b), brass = rgb(0xd9b13b), red = rgb(0x9a1a1a);
    m.cylinder(M4::trs({0, 1.55f, 2.6f}, Q::rx(-PI / 2)), .62f, .62f, 3.6f, P(body, M_PAINT), 24);  // boiler
    for (int k = 0; k < 3; k++) m.torus(M4::trs({0, 1.55f, .7f - k * 1.1f}, Q::rx(PI / 2)), .63f, .025f, P(brass, M_GOLD), 24, 6);
    m.cylinder(M4::translate({0, 2.1f, 2.0f}), .2f, .3f, .9f, P(black, M_METAL), 14);              // smokestack
    m.cylinder(M4::translate({0, 3.0f, 2.0f}), .33f, .26f, .2f, P(black, M_METAL), 14);
    m.sphere(M4::trs({0, 2.15f, .6f}, {}, {.22f, .2f, .22f}), P(brass, M_GOLD), 12, 8);        // dome
    m.roundBox(M4::translate({0, 1.9f, -1.6f}), {.9f, .95f, .8f}, .06f, P(body, M_PAINT), 2);     // cab
    m.roundBox(M4::translate({0, 2.92f, -1.6f}), {1.0f, .07f, .95f}, .05f, P(black, M_METAL), 2);
    m.box(M4::translate({0, 2.25f, -.85f}), {.45f, .3f, .02f}, P(rgb(0xffc77a), M_WINDOW));
    m.box(M4::translate({0, .95f, .4f}), {.85f, .12f, 3.0f}, P(red, M_PAINT));                     // frame
    m.sphere(M4::trs({0, 1.5f, 3.15f}, {}, {.2f, .2f, .08f}), P(rgb(0xfff0c0), M_LAMP), 12, 8); // headlamp
    m.cone(M4::trs({0, .55f, 3.4f}, Q::rx(1.0f)), .7f, .6f, P(red, M_PAINT), 4);                   // cow catcher
    for (int k = 0; k < 3; k++) for (int sd = -1; sd <= 1; sd += 2)
        m.cylinder(M4::trs({sd * .78f, .55f, 1.6f - k * 1.2f}, Q::rz(PI / 2)), .5f, .5f, .1f, P(red, M_PAINT), 20);
    m.computeBounds(); return m;
}

MeshData railCar(Style s, V3 body, bool passenger) {
    MeshData m; V3 black = rgb(0x18191b);
    m.roundBox(M4::translate({0, 1.7f, 0}), {1.05f, .95f, 3.2f}, .1f, P(body, M_PAINT), 2);
    m.roundBox(M4::translate({0, 2.75f, 0}), {1.15f, .12f, 3.3f}, .1f, P(black, M_METAL), 2);
    m.roundBox(M4::translate({0, 2.92f, 0}), {1.1f, .1f, 3.25f}, .1f, P(SNOW, M_SNOW), 2);
    if (passenger) for (int k = 0; k < 5; k++) for (int sd = -1; sd <= 1; sd += 2) m.box(M4::translate({sd * 1.06f, 2.0f, -2.4f + k * 1.2f}), {.02f, .3f, .38f}, P(rgb(0xffc77a), M_WINDOW));
    m.box(M4::translate({0, .75f, 0}), {.8f, .1f, 3.1f}, P(black, M_METAL));
    for (int k = -1; k <= 1; k += 2) for (int sd = -1; sd <= 1; sd += 2) m.cylinder(M4::trs({sd * .7f, .42f, k * 2.2f}, Q::rz(PI / 2)), .4f, .4f, .1f, P(black, M_METAL), 16);
    m.computeBounds(); return m;
}

MeshData rails(Style s, float x0, float x1, float z, float gauge) {
    MeshData m; V3 steel = rgb(0x6a6a70), wood = rgb(0x3a2a20);
    for (int sd = -1; sd <= 1; sd += 2) m.box(M4::translate({(x0 + x1) / 2, .1f, z + sd * gauge / 2}), {(x1 - x0) / 2, .04f, .035f}, P(steel, M_STEEL));
    for (float x = x0; x < x1; x += .7f) m.box(M4::translate({x, .03f, z}), {.12f, .04f, gauge * .75f}, P(wood, M_WOOD));
    m.computeBounds(); return m;
}

MeshData ladder(Style s, float h) {
    MeshData m; V3 wood = rgb(0x8a6a44);
    for (int sd = -1; sd <= 1; sd += 2) m.roundBox(M4::translate({sd * .22f, h / 2, 0}), {.025f, h / 2, .03f}, .01f, P(wood, M_WOOD), 1);
    for (float y = .25f; y < h; y += .222f) m.cylinder(M4::trs({-.22f, y, 0}, Q::rz(-PI / 2)), .015f, .015f, .44f, P(wood, M_WOOD), 6);
    m.computeBounds(); return m;
}

MeshData marketStall(Style s, V3 canopy, uint32_t seed, std::vector<LightOut>* lights, const M4* place, bool highDetail) {
    MeshData m; Rng r(seed);
    const V3 wood = rgb(0x7a5234), darkWood = rgb(0x4a2e1c), cedar = rgb(0x5e3c24), brass = rgb(0xe0b844);
    // Front serving counter shifted forward (z = +0.36) leaving clear interior floor space (z = -0.55..+0.12)
    // so the vendor stands comfortably inside the stall behind the counter!
    m.roundBox(M4::translate({0, .48f, .36f}), {1.20f, .48f, .22f}, .035f, P(wood, M_BENCHWOOD), 1);
    m.roundBox(M4::translate({0, .98f, .38f}), {1.26f, .035f, .27f}, .015f, P(darkWood, M_BENCHWOOD), 1);
    for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) {
        float pz = b > 0 ? .52f : -.56f;
        m.cylinder(M4::translate({a * 1.16f, 0, pz}), .045f, .042f, 2.32f, P(darkWood, M_BENCHWOOD), 8);
    }
    // Back timber wall & display shelf so stalls frame the vendor with warm light instead of open void behind.
    m.box(M4::translate({0, 1.12f, -.58f}), {1.20f, 1.12f, .035f}, P(cedar * .82f, M_BENCHWOOD));
    m.roundBox(M4::translate({0, 1.28f, -.44f}), {1.12f, .028f, .13f}, .008f, P(wood, M_BENCHWOOD), 1);

    // Striped canopy / chalet roof + snow cap.
    for (int k = 0; k < 8; k++) {
        V3 c = (k & 1) ? canopy : rgb(0xf2efe6);
        m.roundBox(M4::trs({-1.2f + (k + .5f) * .3f, 2.36f, .02f}, Q::rx(.14f)), {.152f, .04f, .82f}, .02f, P(c, M_CLOTH), 1);
    }
    m.roundBox(M4::trs({0, 2.44f, .02f}, Q::rx(.14f)), {1.27f, .06f, .85f}, .05f, P(SNOW, M_SNOW), 2);

    // Countertop holiday goods (spaced to leave a clean serving/handoff zone near x = +0.15).
    for (int k = 0; k < 6; k++) {
        float gx = -1.02f + k * .40f + (k >= 3 ? .14f : 0.f);
        MeshData g = giftBox(s, V3{.085f, .068f, .085f} * r.range(.85f, 1.25f), k & 1 ? rgb(0xc8202e) : rgb(0x2f7a3c), rgb(0xf2c14e));
        m.append(g, M4::trs({gx, 1.015f, .36f + r.range(-.10f, .10f)}, Q::ry(r.range(-.5f, .5f))));
    }

    if (highDetail) {
        // Ultra-High Christkindlmarkt wooden chalet details: board-and-batten side walls, carved alpine eaves fascia,
        // translucent hanging icicles, raised counter panels & festive runner cloth, glowing shelf jars & mini trees,
        // steaming copper mulled-cider urn, candy-cane jar, evergreen garland with bows, hanging brass lanterns & side barrel!
        for (int sd = -1; sd <= 1; sd += 2) {
            m.box(M4::translate({sd * 1.18f, .52f, -.04f}), {.032f, .52f, .56f}, P(cedar, M_BENCHWOOD));
            m.box(M4::translate({sd * 1.18f, 1.42f, -.36f}), {.030f, .42f, .24f}, P(cedar, M_BENCHWOOD));
            // Diagonal timber knee-braces framing the front serving opening
            m.box(M4::trs({sd * 1.02f, 2.06f, .50f}, Q::rz(sd * .68f)), {.035f, .24f, .035f}, P(darkWood, M_BENCHWOOD));
        }
        // Vertical battens on back wall + recessed counter trim panels + holiday runner cloth
        for (int b = -4; b <= 4; b++)
            m.box(M4::translate({b * .28f, 1.12f, -.54f}), {.022f, 1.10f, .016f}, P(darkWood, M_BENCHWOOD));
        for (int p = -1; p <= 1; p++)
            m.roundBox(M4::translate({p * .74f, .48f, .585f}), {.30f, .32f, .014f}, .008f, P(darkWood, M_BENCHWOOD), 1);
        m.roundBox(M4::translate({.18f, .86f, .52f}), {.32f, .16f, .16f}, .012f, P(canopy, M_CLOTH), 1);
        m.box(M4::translate({.18f, .71f, .67f}), {.32f, .025f, .012f}, P(brass, M_GOLD));

        // Upper display shelf + glowing honey/jam jars, ornaments & frosted mini spruces on back shelves
        m.roundBox(M4::translate({0, 1.72f, -.44f}), {1.12f, .026f, .12f}, .008f, P(wood, M_BENCHWOOD), 1);
        for (int j = 0; j < 6; j++) {
            float jx = -.92f + j * .37f;
            V3 jCol = (j % 3 == 0) ? rgb(0xf0a838) : (j % 3 == 1) ? rgb(0xc8242c) : rgb(0xd88828);
            m.cylinder(M4::translate({jx, 1.31f, -.43f}), .038f, .038f, .095f, P(jCol, M_WINDOW), 10);
            m.cylinder(M4::translate({jx, 1.405f, -.43f}), .032f, .032f, .018f, P(brass, M_GOLD), 10);
            if (j % 2 == 0)
                m.cone(M4::translate({jx + .12f, 1.745f, -.44f}), .075f, .24f, P(rgb(0x1e5832), M_NEEDLES), 8);
            else
                m.append(giftBox(s, {.075f, .065f, .070f}, canopy, brass), M4::translate({jx, 1.745f, -.44f}));
        }

        // Steaming polished-copper mulled-cider urn & glass candy-cane jar on the front counter
        m.cylinder(M4::translate({-.58f, 1.015f, .40f}), .085f, .095f, .24f, P(rgb(0xc86e38), M_GOLD), 14);
        m.sphere(M4::trs({-.58f, 1.26f, .40f}, {}, {.090f, .048f, .090f}), P(brass, M_GOLD), 12, 6);
        m.cylinder(M4::translate({.62f, 1.015f, .42f}), .055f, .055f, .14f, P(rgb(0xd8eef8), M_GLASSORN), 12);
        for (int cc = -1; cc <= 1; cc++)
            m.cylinder(M4::trs({.62f + cc * .018f, 1.04f, .42f}, Q::rz(cc * .18f)), .008f, .008f, .17f, P(cc == 0 ? rgb(0xf6f2ec) : rgb(0xd41c24), M_PAINT), 6);

        // Carved wooden front headboard sign, scalloped alpine fascia, evergreen garland with bows & icicles!
        m.roundBox(M4::translate({0, 2.66f, .72f}), {.86f, .18f, .032f}, .014f, P(darkWood, M_BENCHWOOD), 1);
        m.roundBox(M4::translate({0, 2.66f, .742f}), {.78f, .13f, .014f}, .008f, P(canopy * .88f, M_PAINT), 1);
        m.roundBox(M4::translate({0, 2.86f, .72f}), {.90f, .032f, .055f}, .024f, P(SNOW, M_SNOW), 2);
        std::vector<V3> gar = {{-1.18f, 2.18f, .60f}, {-.58f, 2.06f, .62f}, {0.f, 2.16f, .60f}, {.58f, 2.06f, .62f}, {1.18f, 2.18f, .60f}};
        m.tube(gar, std::vector<float>(gar.size(), .058f), P(rgb(0x1b4e2c), M_NEEDLES), 7);
        for (float bx : {-1.14f, 0.f, 1.14f})
            m.sphere(M4::trs({bx, 2.18f, .65f}, {}, {.065f, .048f, .035f}), P(rgb(0xc81a22), M_CLOTH), 8, 6);
        for (int ic = 0; ic < 13; ic++) {
            float ix = -1.14f + ic * .19f;
            float ilen = .10f + .14f * ((ic * 5 + int(seed)) % 3) * .5f;
            m.cone(M4::trs({ix, 2.24f, .82f}, Q::rx(PI)), .013f, ilen, P(rgb(0xd6ecfc), M_ICE), 6);
        }
        // Twin warm brass lanterns suspended inside the stall eaves + oak barrel & gift crate beside the stall!
        for (int sd = -1; sd <= 1; sd += 2) {
            m.append(lantern(s), M4::trs({sd * .82f, 1.78f, .24f}, {}, V3{1, 1, 1} * .76f));
        }
        m.cylinder(M4::translate({1.44f, 0, .28f}), .21f, .23f, .62f, P(wood, M_WOOD), 14);
        m.torus(M4::translate({1.44f, .16f, .28f}), .22f, .012f, P(rgb(0x282626), M_METAL), 14, 5);
        m.torus(M4::translate({1.44f, .46f, .28f}), .22f, .012f, P(rgb(0x282626), M_METAL), 14, 5);
        m.cylinder(M4::translate({1.44f, .62f, .28f}), .21f, .21f, .025f, P(SNOW, M_SNOW), 14);
    }

    std::vector<V3> path{{-1.2f, 2.22f, .58f}, {1.2f, 2.22f, .58f}};
    m.append(stringLights(s, path, highDetail ? 20 : 14, seed, nullptr, .12f, false, highDetail), M4{});
    pushLight(lights, place, {0, 1.88f, .85f}, V3{1.45f, .92f, .44f} * (highDetail ? 1.25f : 1.0f), 6.2f, .08f);
    m.computeBounds(); return m;
}

MeshData windmill(Style s) {
    MeshData m; V3 wall = rgb(0xe8dccb);
    m.lathe(M4{}, {{1.3f, 0}, {1.25f, 2.5f}, {1.0f, 4.5f}, {.9f, 4.6f}}, P(wall, M_PAINT), 20);
    m.lathe(M4::translate({0, 4.55f, 0}), {{1.15f, 0}, {.6f, .8f}, {.05f, 1.4f}}, P(rgb(0x4a3a30), M_ROOF), 20);
    m.lathe(M4::translate({0, 4.62f, 0}), {{1.15f, 0}, {.58f, .82f}, {.05f, 1.42f}}, P(SNOW, M_SNOW), 20);
    m.box(M4::translate({0, .9f, 1.27f}), {.4f, .9f, .05f}, P(rgb(0x6b2a20), M_PAINT));
    m.box(M4::translate({0, 3.0f, 1.12f}), {.25f, .3f, .05f}, P(rgb(0xffc77a), M_WINDOW));
    m.computeBounds(); return m;
}

MeshData windmillSails(Style s) {
    MeshData m; V3 wood = rgb(0x6a4a30), cloth = rgb(0xf0ebe0);
    m.cylinder(M4::trs({0, 0, -.2f}, Q::rx(PI / 2)), .12f, .1f, .4f, P(wood, M_WOOD), 10);
    for (int k = 0; k < 4; k++) {
        Q q = Q::rz(k * PI / 2);
        m.box(M4::trs(q.rotate({0, 1.6f, .25f}), q), {.05f, 1.6f, .04f}, P(wood, M_WOOD));
        m.box(M4::trs(q.rotate({.28f, 1.9f, .27f}), q), {.24f, 1.2f, .01f}, P(cloth, M_CLOTH));
    }
    m.computeBounds(); return m;
}

MeshData nativityShelter(Style s, std::vector<LightOut>* lights, const M4* place) {
    MeshData m; V3 wood = rgb(0x5a4030);
    for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) m.cylinder(M4::trs({a * 1.6f, 0, b * 1.0f}, Q::rz(a * .02f)), .09f, .08f, 2.4f + (b < 0 ? .3f : 0), P(wood, M_BARK), 10);
    m.roundBox(M4::trs({0, 2.7f, 0}, Q::rx(.18f)), {1.95f, .07f, 1.35f}, .04f, P(rgb(0x6b5a40), M_ROOF), 2);
    m.roundBox(M4::trs({0, 2.82f, 0}, Q::rx(.18f)), {2.0f, .12f, 1.4f}, .1f, P(SNOW, M_SNOW), 3);
    for (int k = -1; k <= 1; k += 2) m.cylinder(M4::trs({-1.65f, 2.45f, k * .95f}, Q::rz(-PI / 2)), .07f, .07f, 3.3f, P(wood, M_BARK), 8);
    // Back wall of boards.
    for (int k = 0; k < 8; k++) m.roundBox(M4::trs({-1.4f + k * .4f, 1.3f, -1.1f}, Q::rz(.02f * (k % 3 - 1))), {.19f, 1.3f, .03f}, .02f, P(wood * (.85f + .05f * (k % 3)), M_WOOD), 1);
    // Straw floor.
    m.cylinder(M4::trs({0, 0, 0}, {}, {1.5f, 1, .8f}), 1.f, .95f, .06f, P(rgb(0xc9a75a), M_COTTON), 24);
    MeshData lt = lantern(s);
    m.append(lt, M4::translate({.6f, 2.0f, .3f}));
    pushLight(lights, place, {.6f, 2.15f, .3f}, V3{1.4f, .8f, .4f}, 7, .2f);
    // Star on the roof.
    MeshData st = star(s, .22f); m.append(st, M4::translate({0, 3.25f, .35f}));
    m.computeBounds(); return m;
}

MeshData manger(Style s) {
    MeshData m; V3 wood = rgb(0x7a5a3a);
    for (int sd = -1; sd <= 1; sd += 2) {
        m.roundBox(M4::trs({0, .3f, sd * .18f}, Q::rx(sd * -.35f)), {.45f, .16f, .02f}, .01f, P(wood, M_WOOD), 1);
        m.box(M4::trs({sd * .42f, .2f, 0}, Q::rz(0)), {.03f, .2f, .22f}, P(wood, M_WOOD));
    }
    m.sphere(M4::trs({0, .42f, 0}, {}, {.42f, .08f, .2f}), P(rgb(0xd9b766), M_COTTON), 16, 8);
    m.computeBounds(); return m;
}

MeshData horse(Style s) { MeshData m; return m; }

MeshData waterfallSheet(float w, float h) {
    MeshData m; m.grid(-w / 2, 0, w / 2, h, 24, 32, [](float, float) { return 0.f; }, [](float, float, float, V3) { return Paint{rgb(0xdfeef2), M_WATER}; });
    m.computeBounds(); return m;
}

MeshData plungeFalls(Style s, uint32_t seed, float wTop, float wBottom, float h, V3 behind) {
    MeshData m; const int nx = 28, ny = 48;
    // Rows from the lip (v = 0) down to the plunge pool (v = 1). The curtain leaves the lip with a little
    // forward throw, bows outward and spreads; its edges fray into ragged tongues. The water itself is drawn by
    // the shader from each vertex's place on the curtain (setFallsCurtain); the vertex colour is the rock behind,
    // which shows through where the veil thins.
    for (int j = 0; j <= ny; j++) for (int k = 0; k <= nx; k++) {
        float v = j / float(ny), u = k / float(nx) * 2 - 1;
        float w = mix(wTop, wBottom, std::pow(v, .8f)) * .5f;
        float fray = 1 + .12f * noise1(v * 6 + u * 2, seed) * std::fabs(u);
        float x = u * w * fray, y = h * (1 - v);
        float z = h * .06f * std::sin(v * PI * .9f) + w * .18f * (1 - u * u) + (mini(s) ? .02f * h * noise2(u * 3, v * 5, seed) : 0);
        V3 n = normalize(V3{u * .5f, .15f, 1});
        uint32_t vi = m.add({x, y, z}, n, P(behind, M_FALLS));
        setFallsCurtain(m.v[vi], u, v, .5f + .5f * noise2(u * 2.3f, 7, seed), h);
    }
    for (int j = 0; j < ny; j++) for (int k = 0; k < nx; k++) {
        uint32_t a = uint32_t(j * (nx + 1) + k), b = a + nx + 1; m.quad(a, b, b + 1, a + 1);
    }
    m.computeBounds(); return m;
}

} // namespace wp
