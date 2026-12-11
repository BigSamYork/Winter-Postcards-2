#include "glacier.hpp"
#include "../core/random.hpp"
#include <array>

namespace wp {
namespace {

Paint P(V3 c, uint8_t m) { return {c, m}; }
bool mini(Style s) { return s == Style::Miniature; }

// The spec's needle-cone radius (tree-local, metres): the outer envelope of the needles (its cavity term is full at r = R).
// The hooks, strands and garlands rest cleanly on the outer bough tips.
float coneR(float y) { return std::max(.10f, .86f * std::pow(std::max(0.f, 1 - (y - .18f) / 2.46f), .82f)); }
constexpr float kTipOut = .045f, kCrown = 2.64f;
constexpr int kStrandLamps = 9, kTotalLamps = 202;

// Clamp any tree-local decoration point radially onto the fir's true conical bough envelope so zero ornaments
// or lights ever float in empty space on the right or left side (Item 4.1).
V3 clampToCone(V3 local, float maxRatio = 1.01f, float minRatio = 0.0f) {
    float r = std::hypot(local.x, local.z);
    if (r < 1e-4f) return local;
    float R = coneR(clamp(local.y, .18f, kCrown - .06f));
    float maxR = R * maxRatio, minR = R * minRatio;
    float nr = clamp(r, minR, maxR);
    if (std::fabs(nr - r) > 1e-5f) {
        float sc = nr / r;
        local.x *= sc; local.z *= sc;
    }
    return local;
}

// ------------------------------------------------------------------ meshes
struct Needles { V3 needle, frost, snow; float frosty, snowy; uint32_t seed; };

// One flat spray of needles: an arched, ragged-edged strip along `dir` that rises a little then droops, needles (and
// patches of snow) on top, a darker underside below.
void spray(MeshData& m, V3 o, V3 dir, float len, float W, float lift, float droop, float ph, const Needles& c, int S) {
    const V3 side = normalize(cross({0, 1, 0}, dir));
    auto at = [&](float s, float j) {
        float w = W * (.45f + s - .8f * s * s) * (.84f + .16f * std::sin(s * 19.f + ph));
        return o + dir * (len * s) + side * (j * w * .5f) + V3{0, len * (lift * s - droop * s * s) - .28f * w * j * j, 0};
    };
    const int J = 2;
    for (int under = 0; under < 2; under++) {
        uint32_t base = uint32_t(m.v.size());
        for (int i = 0; i <= S; i++) for (int k = 0; k <= J; k++) {
            float s = i / float(S), j = k / float(J) * 2 - 1;
            V3 p = at(s, j);
            V3 ds = at(std::min(1.f, s + .03f), j) - at(std::max(0.f, s - .03f), j);
            V3 dj = at(s, std::min(1.f, j + .1f)) - at(s, std::max(-1.f, j - .1f));
            V3 n = normalize(cross(dj, ds)); if (n.y < 0) n = -n;
            if (under) { m.add(p - V3{0, .012f * (1 - .5f * s), 0}, -n, P(c.needle * .42f, M_NEEDLES)); continue; }
            Paint paint = P(mix(c.needle, c.frost, c.frosty * (.05f + .22f * s * s * s)), M_NEEDLES);
            float load = noise2(p.x * 7 + p.y * 2, p.z * 7 - p.y * 3, c.seed) + c.snowy - .5f * s * s - .35f * std::fabs(j) + .6f * (n.y - .85f);
            if (load > .25f) paint = P(c.snow, M_SNOW);
            m.add(p, n, paint);
        }
        for (int i = 0; i < S; i++) for (int k = 0; k < J; k++) {
            uint32_t q = base + uint32_t(i * (J + 1) + k); m.quad(q, q + 1, q + J + 2, q + J + 1);
        }
    }
}

// One drooping bough: a narrow main spray from the trunk out to its tip with side sprays fanning off it (fishbone).
void bough(MeshData& m, Rng& r, float a, float y0, bool mn) {
    const V3 out{std::cos(a), 0, std::sin(a)};
    float taper = sat((kCrown - y0) / .55f);
    float drop = .05f + .14f * coneR(y0) * taper;
    float yt = y0 - drop, r0 = .02f, rt = (coneR(yt) * (.55f + .45f * taper) + kTipOut * taper) * r.range(.94f, 1.04f);
    float L = std::max(.04f, rt - r0), lift = r.range(.06f, .16f), droop = lift + drop / L;
    Needles c;
    c.needle = (mn ? rgb(0x2f5c40) : rgb(0x2a4a36)) * r.range(.85f, 1.15f);
    c.frost = mn ? V3{.42f, .48f, .47f} : V3{.37f, .43f, .42f};
    c.snow = mn ? V3{.86f, .89f, .93f} : V3{.67f, .73f, .77f};
    c.frosty = r.range(.5f, 1.f); c.snowy = r.uni() < .45f ? r.range(.1f, .45f) : -.6f;
    c.seed = uint32_t(std::fabs(a) * 977 + y0 * 3301);
    V3 o = out * r0 + V3{0, y0, 0};
    spray(m, o, out, L, .05f + .1f * L, lift, droop, r.range(0, TAU), c, 6);
    int sides = L < .2f ? 2 : L < .45f ? 4 : 6;
    for (int k = 0; k < sides; k++) {
        float s = .22f + .62f * (k + .5f) / sides, sgn = (k & 1) ? 1.f : -1.f, ang = sgn * r.range(.6f, .95f);
        V3 at = o + out * (L * s) + V3{0, L * (lift * s - droop * s * s), 0};
        V3 d{out.x * std::cos(ang) - out.z * std::sin(ang), 0, out.x * std::sin(ang) + out.z * std::cos(ang)};
        float ls = L * (.46f - .26f * s) * r.range(.85f, 1.15f);
        spray(m, at, d, ls, ls * .6f, r.range(0, .08f), r.range(.25f, .5f), r.range(0, TAU), c, 3);
    }
}

MeshData elfFir(Style s) {
    MeshData m; Rng r(2264); const bool mn = mini(s);
    const V3 needle = mn ? rgb(0x2f5c40) : rgb(0x2a4a36);
    m.cylinder(M4{}, .055f, .01f, 2.6f, P(rgb(0x4a3526), M_BARK), 10, false);
    // A dark core so the gaps between the boughs read as depth, not sky.
    std::vector<V2> core;
    for (int k = 0; k <= 24; k++) { float y = mix(.12f, kCrown - .03f, k / 24.f); core.push_back({std::max(.004f, coneR(y) * .72f * sat((kCrown - .03f - y) / .35f)), y}); }
    m.lathe(M4{}, core, P(needle * .3f, M_NEEDLES), 24);
    // Whorls of boughs from the skirt to the crown, each turned by the golden angle.
    float y = .18f; int w = 0;
    while (y < kCrown - .07f) {
        float c = coneR(y);
        int nb = std::max(4, int(std::lround(3 + 8.f * c / .84f)));
        float a0 = w * 2.39996f + r.range(0, .5f);
        for (int b = 0; b < nb; b++) bough(m, r, a0 + TAU * (b + r.range(-.2f, .2f)) / nb, y + r.range(-.015f, .015f), mn);
        y += .06f + .085f * c / .84f; w++;
    }
    // Leader shoot through the crown socket into the star the Yeti seats there, in a tuft of upturned sprays.
    m.cone(M4::translate({0, kCrown - .26f, 0}), .035f, .36f, P(needle, M_NEEDLES), 10);
    Needles c{needle, mn ? V3{.42f, .48f, .47f} : V3{.37f, .43f, .42f}, mn ? V3{.86f, .89f, .93f} : V3{.67f, .73f, .77f}, .6f, -.6f, 77};
    for (int k = 0; k < 6; k++) {
        float a = k * TAU / 6 + r.range(-.3f, .3f), up = r.range(.75f, 1.05f);
        V3 d = normalize(V3{std::cos(a) * std::cos(up), std::sin(up), std::sin(a) * std::cos(up)});
        spray(m, {0, kCrown - .17f + .03f * (k & 1), 0}, d, r.range(.15f, .2f), .07f, 0, .15f, r.range(0, TAU), c, 3);
    }
    m.computeBounds(); return m;
}

MeshData rodMesh(V3 c, uint8_t mat) { MeshData m; m.cylinder(M4{}, 1, 1, 1, P(c, mat), 7, false); m.computeBounds(); return m; }
MeshData ribbonMesh(Style s) { return rodMesh(mini(s) ? rgb(0xa8121e) : rgb(0xb3101c), mini(s) ? M_FELT : M_GLOSSY); }
MeshData wireMesh(Style) { return rodMesh(rgb(0x14301c), M_PAINT); }

MeshData lampMesh(Style s) {
    MeshData m; m.sphere(M4::scale(mini(s) ? V3{.011f, .014f, .011f} : V3{.0095f, .0135f, .0095f}), P({1, 1, 1}, M_LAMP), 8, 6);
    m.computeBounds(); return m;
}

// Hangs from its loop at the origin.
MeshData bellMesh(Style s) {
    MeshData m; float k = mini(s) ? 1.2f : 1.f;
    std::vector<V2> pr = {{.0125f, -.025f}, {.012f, -.022f}, {.0088f, -.017f}, {.0072f, -.011f}, {.0068f, -.006f}, {.0045f, -.0018f}, {.0005f, -.0004f}};
    for (auto& q : pr) { q.x *= k; q.y *= k; }
    m.lathe(M4{}, pr, P(rgb(0xd9b13b), M_GOLD), 14);
    m.sphere(M4::trs({0, -.0258f * k, 0}, {}, V3{1, 1, 1} * .0032f * k), P(rgb(0xa8822a), M_GOLD), 6, 4);
    m.torus(M4::trs({0, .0012f * k, 0}, Q::rx(PI / 2)), .0022f * k, .0007f * k, P(rgb(0xd9b13b), M_GOLD), 8, 4);
    m.computeBounds(); return m;
}

// A hero-scale red-and-white Christmas candy cane hooked over the boughs/garland (~15 cm tall, bold spiral stripes).
MeshData caneMesh(Style s) {
    MeshData m; float k = mini(s) ? 1.15f : 1.f, R = .024f;
    std::vector<V3> path;
    for (int i = 0; i <= 14; i++) path.push_back(V3{-R, mix(-.145f, -R, i / 14.f), 0});
    for (int i = 1; i <= 16; i++) { float th = mix(PI, -.35f, i / 16.f); path.push_back(V3{R * std::cos(th), -R + R * std::sin(th), 0}); }
    for (auto& p : path) p = p * k;
    for (size_t i = 0; i + 1 < path.size(); i += 2) {
        std::vector<V3> piece(path.begin() + std::ptrdiff_t(i), path.begin() + std::ptrdiff_t(std::min(path.size(), i + 3)));
        if (piece.size() < 2) break;
        bool red = (i / 2) % 2 == 0;
        m.tube(piece, std::vector<float>(piece.size(), .0088f * k), P(red ? rgb(0xc81622) : rgb(0xf6f2ec), M_GLOSSY), 8);
    }
    m.computeBounds(); return m;
}

// Sculpted 3D festive velvet ribbon bow with center knot and two cascading angled ribbon tails (Item 4.2).
MeshData bowMesh(Style s, int variant) {
    MeshData m; float k = mini(s) ? 1.15f : 1.f;
    V3 col = (variant & 1) ? rgb(0xd4a438) : rgb(0xc21420);
    V3 trim = (variant & 1) ? rgb(0xb81420) : rgb(0xe4b84a);
    uint8_t mat = mini(s) ? M_FELT : M_CLOTH;
    // Center knot
    m.sphere(M4::trs({0, 0, .012f * k}, {}, V3{.020f, .018f, .016f} * k), P(col, mat), 10, 8);
    // Double puffed bow loops on left & right
    for (int sd = -1; sd <= 1; sd += 2) {
        m.sphere(M4::trs({sd * .048f * k, .016f * k, .006f * k}, Q::rz(sd * .34f) * Q::ry(-sd * .22f),
                         V3{.046f, .026f, .016f} * k), P(col, mat), 12, 8);
        m.sphere(M4::trs({sd * .042f * k, -.010f * k, .004f * k}, Q::rz(-sd * .22f) * Q::ry(-sd * .18f),
                         V3{.038f, .020f, .013f} * k), P(col * .92f, mat), 10, 6);
        // Flowing ribbon tails hanging down gracefully
        std::vector<V3> tail = {
            {sd * .010f * k, -.008f * k, .010f * k},
            {sd * .032f * k, -.058f * k, .016f * k},
            {sd * .048f * k, -.118f * k, .010f * k},
        };
        m.tube(tail, {.013f * k, .015f * k, .016f * k}, P(col, mat), 6);
        m.sphere(M4::trs({sd * .048f * k, -.120f * k, .010f * k}, {}, V3{.011f, .007f, .007f} * k), P(trim, M_GOLD), 6, 4);
    }
    m.computeBounds(); return m;
}

// A glass ball on its cap, hanging from the origin (the same hang as the hook ornaments).
MeshData glassMesh(Style, int c) {
    static const uint32_t cols[4] = {0x2a4fb0, 0xd8dde6, 0x9a2a6a, 0x2f8a4a};
    MeshData m;
    m.cylinder(M4::translate({0, -.03f, 0}), .008f, .008f, .03f, P(rgb(0xd9b13b), M_GOLD), 8);
    m.sphere(M4::trs({0, -.075f, 0}, {}, V3{1, 1, 1} * .045f), P(rgb(cols[c & 3]), M_GLASSORN), 16, 12);
    m.computeBounds(); return m;
}

// ------------------------------------------------------------------ the build
// The 76 garland lamps (202 less 14 strands of 9) shared out by garland length.
const std::array<int, 18>& garlandLamps() {
    static const std::array<int, 18> counts = [] {
        std::array<float, 18> len{}; float total = 0;
        for (auto& p : elfPieces()) if (p.kind == ElfPieceKind::Garland) { len[size_t(p.index)] = p.length; total += p.length; }
        const int lamps = kTotalLamps - 14 * kStrandLamps;
        std::array<int, 18> c{}; std::array<float, 18> rem{}; int used = 0;
        for (size_t j = 0; j < 18; j++) { float q = lamps * len[j] / total; c[j] = int(q); rem[j] = q - float(c[j]); used += c[j]; }
        while (used < lamps) { size_t b = size_t(std::max_element(rem.begin(), rem.end()) - rem.begin()); c[b]++; rem[b] = -1; used++; }
        return c;
    }();
    return counts;
}

int lampsOn(const ElfPiece& p) {
    return p.kind == ElfPieceKind::Strand ? kStrandLamps : p.kind == ElfPieceKind::Garland ? garlandLamps()[size_t(p.index)] : 0;
}

// The piece's line in its own coordinates: it drapes below the chord and bows out over the boughs.
V3 along(const ElfPiece& p, float u) {
    bool strand = p.kind == ElfPieceKind::Strand;
    float sag = strand ? .016f + .05f * p.length : .03f + .07f * p.length;
    float bow = strand ? .02f : p.index % 9 < 6 ? .052f : .03f;
    float b = std::sin(PI * u);
    return {u * p.length, -sag * b, bow * b};
}

// workshop.hlsl lamp colour (§2.11), T = show clock; local = tree-local position.
V3 lampColour(V3 local, float T, bool show) {
    float c = std::floor(local.y * 4) + .61f * std::floor(local.x * 3);
    float glint = .77f + .28f * std::sin(.97f * T + 2 * c) + .08f * std::sin(3.03f * T + c) + .34f * std::pow(sat(std::cos(1.43f * T - c)), 9.f);
    V3 col = V3{1.45f, .64f, .19f} * glint;
    float s = T - 309.65f;
    if (show && s >= 0) {
        float beat = std::sin(3.3f * s - .85f * c) + .43f * std::sin(1.65f * s + .47f * c);
        float pulse = smoothstep(-.32f, .37f, beat);
        V3 jewel = fract(c * .411f) >= .5f ? V3{.09f, 1.10f, .28f} : V3{1.7f, .067f, .018f};
        col = mix(col, jewel * (.14f + 1.32f * pulse), smoothstep(0, 1.75f, s));
    }
    return col;
}

struct Meshes {
    const GpuMesh *fir, *lamp, *ribbon, *wire, *bell, *cane, *bow[2], *glass[4];
    Meshes(Library& lib, Style s) {
        fir = lib.mesh("elfFir", s, elfFir); lamp = lib.mesh("elfLamp", s, lampMesh);
        ribbon = lib.mesh("elfRibbon", s, ribbonMesh); wire = lib.mesh("elfWire", s, wireMesh);
        bell = lib.mesh("elfBell", s, bellMesh); cane = lib.mesh("elfCane", s, caneMesh);
        for (int b = 0; b < 2; b++) bow[b] = lib.mesh("elfBow" + std::to_string(b), s, [b](Style st) { return bowMesh(st, b); });
        for (int c = 0; c < 4; c++) glass[c] = lib.mesh("elfGlass" + std::to_string(c), s, [c](Style st) { return glassMesh(st, c); });
    }
};

struct Decorator {
    FrameDesc& f; const Meshes& M; const ElfTree& tree; bool mn; M4 place;
    int lit = 0; V3 glow{};

    V3 localAt(const ElfPiece& p, float u, bool hung) const {
        V3 loc = p.frame.point(along(p, u));
        if (hung) return clampToCone(loc, p.kind == ElfPieceKind::Strand ? 1.00f : 1.01f);
        // Active hand-held piece: keep cleanly on the camera-facing side of the bough envelope so it never
        // slices through the elf's legs (Item 4.2).
        float r = std::hypot(loc.x, loc.z);
        float R = coneR(clamp(loc.y, .18f, kCrown - .06f));
        if (r < R * 1.04f && r > 1e-4f) {
            float sc = (R * 1.04f) / r;
            loc.x *= sc; loc.z *= sc;
        }
        return loc;
    }
    V3 world(const ElfPiece& p, float u, bool hung) const { return place.point(localAt(p, u, hung)); }
    void rod(const GpuMesh* m, V3 a, V3 b, float rad) {
        V3 d = b - a; float l = length(d); if (l < 1e-5f) return;
        V3 dir = d / l; Instance i; i.world = M4::trs(a - dir * (rad * .5f), fromTo({0, 1, 0}, dir), {rad, l + rad, rad});
        f.add(m, i, false);
    }
    void lamp(V3 local, V3 at, bool hung) {
        V3 c = lampColour(local, tree.lampClock, tree.lightShow);
        Instance i; i.world = M4::trs(at, {}, V3{1, 1, 1} * tree.scale); i.tint = c * .65f; f.add(M.lamp, i, false);
        if (hung) { lit++; glow += c; }
    }
    void hang(const GpuMesh* m, V3 at, float yaw, float sway) {
        Instance i; i.world = M4::trs(at, Q::ry(yaw) * Q::rz(sway), V3{1, 1, 1} * tree.scale); f.add(m, i, false);
    }
    void piece(const ElfPiece& p, bool hung) {
        const float k = tree.scale, T = tree.lampClock;
        if (p.kind == ElfPieceKind::Glass) {
            M4 fm = p.frame;
            if (hung) {
                V3 pos{fm.m[0][3], fm.m[1][3], fm.m[2][3]};
                V3 cl = clampToCone(pos, 0.99f);
                fm.m[0][3] = cl.x; fm.m[1][3] = cl.y; fm.m[2][3] = cl.z;
            }
            Instance i; i.world = place * fm; f.add(M.glass[p.index & 3], i, false); return;
        }
        bool strand = p.kind == ElfPieceKind::Strand;
        const int segs = strand ? 8 : 12;
        V3 prev = world(p, 0, hung);
        for (int s = 1; s <= segs; s++) { V3 q = world(p, s / float(segs), hung); rod(strand ? M.wire : M.ribbon, prev, q, (strand ? (mn ? .003f : .0022f) : (mn ? .012f : .0095f)) * k); prev = q; }
        int n = lampsOn(p);
        for (int j = 0; j < n; j++) {
            float u = (j + .5f) / n; V3 local = localAt(p, u, hung);
            lamp(local, place.point(local) + V3{0, (strand ? -.011f : -.015f) * k, 0}, hung);
        }
        if (strand) return;
        for (int j = 0; j + 1 < n; j++) {
            float u = (j + 1.f) / n, sway = .10f * std::sin(1.9f * T + 1.3f * j + p.index);
            V3 loc = localAt(p, u, hung);
            float outYaw = std::atan2(loc.x, loc.z);
            int pick = (p.index + j) % 3;
            const GpuMesh* om = pick == 0 ? M.cane : pick == 1 ? M.bow[(p.index + j) & 1] : M.bell;
            hang(om, place.point(loc) + V3{0, -.006f * k, 0}, outYaw, sway);
        }
    }
    // Progressive lush decoration fill across lower-center, mid, and upper crown (hero candy canes, festive velvet
    // bows, extra baubles & warm/jewel twinkle bulbs) so the finished tree has zero bare spots (Item 4.2).
    void fillBareSpots() {
        const float T = tree.lampClock, clk = tree.clock, k = tree.scale;
        struct Extra { float y, deg, commit; int kind; }; // kind: 0 cane, 1 red bow, 2 gold bow, 3..6 glass, 7 lamp-cluster
        static const Extra extras[] = {
            // Lower skirt & front-center fill (committed during ground decorating t = 18..55 s)
            {0.44f,  -48.f,  18.f, 0}, {0.46f,   12.f,  22.f, 1}, {0.42f,   62.f,  26.f, 0}, {0.50f,  -15.f,  30.f, 3},
            {0.56f,  -72.f,  34.f, 2}, {0.58f,   38.f,  38.f, 4}, {0.62f,    2.f,  42.f, 0}, {0.66f,   78.f,  46.f, 1},
            // Mid-lower & mid belly fill (committed during festoons t = 55..115 s)
            {0.82f,  -36.f,  58.f, 1}, {0.86f,   24.f,  62.f, 0}, {0.90f,  -66.f,  68.f, 5}, {0.94f,   56.f,  72.f, 2},
            {1.02f,   -6.f,  78.f, 0}, {1.06f,  -48.f,  84.f, 6}, {1.10f,   36.f,  90.f, 1}, {1.16f,  -18.f,  96.f, 3},
            {1.22f,   64.f, 102.f, 0}, {1.26f,  -74.f, 108.f, 2}, {1.30f,   14.f, 114.f, 4},
            // Mid-upper & crown fill (committed during ladder work t = 120..295 s)
            {1.42f,  -38.f, 128.f, 0}, {1.46f,   30.f, 138.f, 1}, {1.52f,   -4.f, 148.f, 5}, {1.58f,  -62.f, 160.f, 2},
            {1.64f,   52.f, 172.f, 0}, {1.72f,  -22.f, 184.f, 1}, {1.78f,   18.f, 196.f, 6}, {1.86f,  -46.f, 208.f, 0},
            {1.94f,   38.f, 220.f, 2}, {2.02f,   -8.f, 232.f, 3}, {2.10f,   26.f, 246.f, 0}, {2.18f,  -30.f, 260.f, 1},
            {2.26f,    8.f, 274.f, 4}, {2.34f,  -18.f, 286.f, 2}, {2.40f,   20.f, 296.f, 5},
        };
        int idx = 0;
        for (const auto& e : extras) {
            idx++;
            if (clk < e.commit) continue;
            float a = e.deg * PI / 180.f;
            float R = coneR(e.y) * .99f;
            V3 loc{std::sin(a) * R, e.y, std::cos(a) * R};
            V3 wpos = place.point(loc);
            float sway = .08f * std::sin(1.7f * T + idx * 1.13f);
            if (e.kind == 0) hang(M.cane, wpos + V3{0, .03f * k, 0}, a, sway);
            else if (e.kind == 1 || e.kind == 2) hang(M.bow[e.kind - 1], wpos, a, sway * .4f);
            else {
                Instance i; i.world = M4::trs(wpos + V3{0, .02f * k, 0}, Q::ry(a) * Q::rz(sway * .5f), V3{1, 1, 1} * k);
                f.add(M.glass[(e.kind - 3) & 3], i, false);
            }
            // Pair each filled cluster with 2 twinkling fairy lights right beside the bough tip so the whole crown glows evenly!
            for (int sd = -1; sd <= 1; sd += 2) {
                float la = a + sd * .14f;
                float ly = e.y + sd * .035f;
                float lR = coneR(clamp(ly, .20f, kCrown - .08f)) * 1.00f;
                V3 lloc{std::sin(la) * lR, ly, std::cos(la) * lR};
                lamp(lloc, place.point(lloc), true);
            }
        }
    }
};

} // namespace

void prewarmElfTree(Library& lib, Style s) { Meshes m(lib, s); (void)m; garlandLamps(); }

int elfLampsLit(float clock) {
    int n = 0;
    for (auto& p : elfPieces()) if (p.commit <= clock) n += lampsOn(p);
    return n;
}

void addElfTree(FrameDesc& f, Library& lib, Style s, const ElfTree& tree) {
    Meshes M(lib, s);
    Decorator d{f, M, tree, mini(s), M4::translate(tree.pos) * M4::scale({tree.scale, tree.scale, tree.scale})};
    Instance fir; fir.world = d.place; fir.variation = .3f; f.add(M.fir, fir);
    for (auto& p : elfPieces()) if (p.commit <= tree.clock) d.piece(p, true);
    d.fillBareSpots();
    for (auto& p : tree.moving) d.piece(p, false);
    // The lamps warm the boughs, the snow and the elves as they go up (and colour them in the show).
    if (d.lit > 0) {
        V3 toCam = normalize(flat(V3{0, 0, 0} - tree.pos)), avg = d.glow / float(d.lit);
        float share = float(d.lit) / kTotalLamps;
        f.lights.push_back({tree.pos + (toCam * 1.1f + V3{0, 1.15f, 0}) * tree.scale, 4.5f * tree.scale + .5f, avg * (.2f + .8f * share), 0});
    }
}

} // namespace wp
