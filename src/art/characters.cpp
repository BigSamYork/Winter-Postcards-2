#include "characters.hpp"
#include "../core/random.hpp"

namespace wp {

namespace {
struct StyleK {
    bool story; float head, hand, foot, eye, blend, clay, cell; uint8_t cloth;
};
StyleK styleK(Style s) {
    if (s == Style::Storybook) return {true, 1.26f, 1.28f, 1.12f, 1.0f, 1.35f, 0.f, .0105f, M_CLOTH};
    return {false, 1.10f, 1.06f, 1.02f, 1.0f, 1.0f, .0016f, .0105f, M_FELT};
}
V3 tone(V3 c, float k) { return {c.x * k, c.y * k, c.z * k}; }
Paint P(V3 c, uint8_t m) { return {c, m}; }
V3 midp(V3 a, V3 b, float t = .5f) { return mix(a, b, t); }
float sq(float x) { return x * x; }

// Rigid eye pair on the head bone. Storybook: white, iris, pupil. Miniature: glossy beads.
void addEyes(MeshData& out, V3 hc, V3 hr, V3 eyeColor, float size, bool story, float spread = .36f, float up = .08f) {
    MeshData eyes;
    for (int side = -1; side <= 1; side += 2) {
        V3 d = normalize({side * spread, up, 1});
        V3 s{d.x * hr.x, d.y * hr.y, d.z * hr.z};
        V3 c = hc + s * .93f;
        V3 fwd = normalize(V3{d.x / hr.x, d.y / hr.y, d.z / hr.z});
        if (story) {
            float r = size;
            eyes.sphere(M4::trs(c, fromTo({0, 0, 1}, fwd), {r, r * 1.12f, r * .8f}), P(rgb(0xf6f4ef), M_EYE), 14, 10);
            V3 ic = c + fwd * (r * .62f);
            eyes.sphere(M4::trs(ic, fromTo({0, 0, 1}, fwd), {r * .62f, r * .66f, r * .3f}), P(eyeColor, M_EYE), 12, 8);
            eyes.sphere(M4::trs(ic + fwd * (r * .16f), fromTo({0, 0, 1}, fwd), {r * .33f, r * .36f, r * .2f}), P(rgb(0x0b0b0e), M_EYE), 10, 6);
            eyes.sphere(M4::trs(ic + fwd * (r * .3f) + V3{-.25f * r, .28f * r, 0}, {}, {r * .12f, r * .12f, r * .08f}), P({4, 4, 4}, M_LAMP), 6, 4);
        } else {
            float r = size * .72f;
            eyes.sphere(M4::trs(c + fwd * (r * .3f), fromTo({0, 0, 1}, fwd), {r, r * 1.05f, r * .7f}), P(rgb(0x0e0c0c), M_EYE), 12, 8);
            eyes.sphere(M4::trs(c + fwd * (r * .85f) + V3{-.3f * r, .35f * r, 0}, {}, {r * .2f, r * .2f, r * .1f}), P({3, 3, 3}, M_LAMP), 6, 4);
        }
    }
    appendRigid(out, eyes, HEAD);
}

void addTube(MeshData& dst, std::vector<V3> pts, float r, Paint p, int bone) {
    MeshData m; std::vector<float> rr(pts.size(), r); rr.front() *= .7f; rr.back() *= .7f;
    m.tube(pts, rr, p, 6); appendRigid(dst, m, bone);
}

// --------------------------------------------------------------------------
// Claudia's AI "ugly Christmas sweater": plum knit with gold starbursts, a cream
// microchip on the chest marked "AI" with gold pins and teal circuit traces, cream/teal
// fair-isle bands at the hem, cuffs and collar; on the back white snowflakes and a
// green A and a red I. Painted in bind space.
const V3 kPlum = rgb(0x6a1f4e), kGold = rgb(0xf3bf45), kTeal = rgb(0x45cfc6), kCream = rgb(0xf4e8cf), kInk = rgb(0x123a4a);

float starburst(float u, float v, float R, int rays) {
    float r = std::sqrt(u * u + v * v) / R; if (r > 1.05f) return 0;
    float a = std::atan2(v, u);
    float spike = std::pow(std::fabs(std::cos(a * rays * .5f)), 6.f);
    float edge = .28f + .72f * spike;
    float core = r < .26f ? 1.f : 0.f;
    return (r < edge || core > 0) ? 1.f : 0.f;
}

// A knitted six-armed snowflake of radius R: a small hexagonal heart, the arms, and two pairs of side branches on each.
bool snowflake(float u, float v, float R) {
    float r = std::sqrt(u * u + v * v); if (r > R) return false;
    if (r < .16f * R) return true;
    const float seg = PI / 3; float a = std::atan2(v, u); a -= seg * std::round(a / seg);
    float x = r * std::cos(a), y = std::fabs(r * std::sin(a));
    if (y < .07f * R) return true;
    auto branch = [&](float x0, float L) {   // a side branch leaving the arm at 60 degrees, outward
        float dx = .5f, dy = .866f, t = clamp((x - x0) * dx + y * dy, 0, L);
        return std::sqrt(sq(x - x0 - dx * t) + sq(y - dy * t)) < .06f * R;
    };
    return branch(.42f * R, .3f * R) || branch(.68f * R, .2f * R);
}

// A stroked capital letter ('A' or 'I') of cap height H centred at the origin: 0 outside, 1 on its outline, 2 inside.
int knitLetter(char c, float u, float v, float H, float stroke, float outline) {
    auto seg = [&](float ax, float ay, float bx, float by) {
        float px = u - ax, py = v - ay, dx = bx - ax, dy = by - ay, t = clamp((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1);
        return std::sqrt(sq(px - dx * t) + sq(py - dy * t));
    };
    const float top = H * .5f, bot = -H * .5f, w = H * .36f;
    float d = c == 'A' ? std::min(std::min(seg(0, top, -w, bot), seg(0, top, w, bot)), seg(-w * .52f, -H * .1f, w * .52f, -H * .1f))
                       : std::min(std::min(seg(0, top, 0, bot), seg(-w * .5f, top, w * .5f, top)), seg(-w * .5f, bot, w * .5f, bot));
    return d < stroke ? 2 : d < stroke + outline ? 1 : 0;
}

std::function<Paint(V3, V3, const Paint&)> aiSweaterPainter(const Bind& j, float hs) {
    return [j, hs](V3 p, V3 n, const Paint& base) -> Paint {
        if (base.mat != M_KNIT || length(base.color - kPlum) > .02f) return base;
        Paint out = base;
        auto put = [&](V3 c) { out.color = c; };
        float pelvisY = j[PELVIS].y, shoulderY = j[LSHOULDER].y, shoulderX = std::fabs(j[LSHOULDER].x);
        float ax = std::fabs(p.x);
        bool sleeve = ax > shoulderX * .92f && p.y < shoulderY + .02f * hs;
        // Stamp helper: a 2D motif on the surface around centre c facing direction f.
        auto stamp = [&](V3 c, V3 f, float& u, float& v) {
            V3 q = p - c; if (dot(n, f) < .15f || std::fabs(dot(q, f)) > .06f * hs) return false;
            V3 t1 = normalize(cross({0, 1, 0}, f)); if (length(cross({0, 1, 0}, f)) < .1f) t1 = {1, 0, 0};
            V3 t2 = cross(f, t1); u = dot(q, t1); v = dot(q, t2); return true;
        };
        // Bands: hem, cuffs and collar (cream with a teal zig-zag and gold dots).
        auto band = [&](float s, float width) {
            if (s < 0 || s > width) return false;
            float zig = std::fabs(fract((p.x + p.z) * 18.f / hs) - .5f) * 2;
            float mid = width * (.3f + .4f * zig);
            if (std::fabs(s - mid) < width * .12f) put(kTeal);
            else if (s < width * .14f || s > width * .86f) put(kInk);
            else put(kCream);
            if (std::fabs(s - width * .5f) < width * .1f && fract((p.x * 9.f + p.z * 9.f) / hs) < .18f) put(kGold);
            return true;
        };
        if (!sleeve && band(p.y - (pelvisY - .07f * hs), .075f * hs)) return out;
        if (sleeve) {
            // Cuff: measured along the forearm from the wrist.
            int s = p.x > 0 ? 0 : 1;
            V3 E = j[s ? RELBOW : LELBOW], W = j[s ? RWRIST : LWRIST];
            float L = length(W - E), t = dot(p - E, W - E) / (L * L);
            if (t > .3f && band((1 - t) * L, .055f * hs)) return out;
            V3 S = j[s ? RSHOULDER : LSHOULDER]; float Lu = length(E - S), tu = dot(p - S, E - S) / (Lu * Lu);
            if (std::fabs(tu - .42f) * Lu < .008f * hs) { put(kTeal); return out; }
        }
        float neckR = std::sqrt(p.x * p.x + (p.z - j[CHEST].z) * (p.z - j[CHEST].z));
        if (!sleeve && p.y > shoulderY - .03f * hs && neckR < .11f * hs) { put((int(p.y * 160 / hs) & 1) ? kCream : rgb(0xe8d8b8)); return out; }
        float u, v;
        // Chest microchip with pins and circuit traces, marked "AI" in big gold letters (readable on the cards).
        V3 chip{0, mix(j[CHEST].y, shoulderY, .46f), j[CHEST].z + .1f * hs};
        if (stamp(chip, {0, 0, 1}, u, v)) {
            float h = .072f * hs, au = std::fabs(u), av = std::fabs(v);
            float box = std::max(au, av);
            if (box < h * .86f) {
                // Letters: cap height 1.2h, strokes .2h; u runs to the viewer's right.
                auto seg = [&](float ax_, float ay, float bx, float by) {
                    float px = u - ax_, py = v - ay, dx = bx - ax_, dy = by - ay;
                    float t = clamp((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1);
                    return std::sqrt(sq(px - dx * t) + sq(py - dy * t));
                };
                const float top = .6f * h, bot = -.6f * h, sw = .1f * h, uA = -.3f * h, uI = .42f * h;
                float dA = std::min(std::min(seg(uA, top, uA - .34f * h, bot), seg(uA, top, uA + .34f * h, bot)), seg(uA - .17f * h, -.12f * h, uA + .17f * h, -.12f * h));
                float dI = std::min(std::min(seg(uI, top, uI, bot), seg(uI - .17f * h, top, uI + .17f * h, top)), seg(uI - .17f * h, bot, uI + .17f * h, bot));
                if (std::min(dA, dI) < sw) { put(kGold); return out; }
                put(kInk); if (std::fabs(au - av) < h * .05f && box > h * .74f) put(kTeal);
                return out;
            }
            if (box < h) { put(kCream); return out; }
            // Pins: four per side.
            float along = au > av ? av : au, across = std::max(au, av);
            if (across < h * 1.28f && std::fabs(fract(along / (h * .5f) + .5f) - .5f) < .17f && along < h * .9f) { put(kGold); return out; }
            // Traces: horizontal from the chip, then 45 degrees, ending in nodes.
            for (int k = -1; k <= 1; k++) {
                float y0 = k * h * .55f, x0 = h * 1.28f, x1 = h * (1.75f + .3f * std::fabs(float(k))), x2 = x1 + h * .55f;
                float y2 = y0 + (k == 0 ? 0.f : k * h * .55f);
                auto seg = [&](float ax_, float ay, float bx, float by) {
                    float px = au - ax_, py = v - ay, dx = bx - ax_, dy = by - ay;
                    float t = clamp((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1);
                    float ex = px - dx * t, ey = py - dy * t; return std::sqrt(ex * ex + ey * ey);
                };
                float d = std::min(seg(x0, y0, x1, y0), seg(x1, y0, x2, y2));
                if (d < h * .08f) { put(kTeal); return out; }
                float nd = std::sqrt((au - x2) * (au - x2) + (v - y2) * (v - y2));
                if (nd < h * .18f) { put(nd < h * .1f ? kGold : kCream); return out; }
            }
        }
        // Gold starbursts (Claude-style sparkles) on the shoulders, sleeves and sides at the front.
        struct Burst { V3 c; V3 f; float r; int rays; };
        const Burst bursts[] = {
            {{shoulderX * .82f, shoulderY - .05f * hs, j[CHEST].z + .07f * hs}, normalize({.5f, .2f, 1}), .036f * hs, 10},
            {{-shoulderX * .82f, shoulderY - .05f * hs, j[CHEST].z + .07f * hs}, normalize({-.5f, .2f, 1}), .036f * hs, 10},
            {{shoulderX * .55f, pelvisY + .1f * hs, j[PELVIS].z + .12f * hs}, normalize({.25f, 0, 1}), .036f * hs, 8},
            {{-shoulderX * .55f, pelvisY + .1f * hs, j[PELVIS].z + .12f * hs}, normalize({-.25f, 0, 1}), .036f * hs, 8},
        };
        for (auto& b : bursts) if (stamp(b.c, b.f, u, v) && starburst(u, v, b.r, b.rays) > 0) { put(kGold); return out; }
        // The back: two white snowflakes (where the back's starbursts were, the same sizes), and between them, in the
        // middle of the back, "AI": a green A and a red I outlined in cream. Seen from behind, u runs to the viewer's
        // right, so the word reads left to right.
        const float yUp = mix(j[CHEST].y, shoulderY, .4f), yLow = pelvisY + .08f * hs;
        if (stamp({0, yUp, j[CHEST].z - .11f * hs}, {0, 0, -1}, u, v) && snowflake(u, v, .07f * hs)) { put(rgb(0xf6f4ef)); return out; }
        if (stamp({0, yLow, j[PELVIS].z - .12f * hs}, {0, 0, -1}, u, v) && snowflake(u, v, .045f * hs)) { put(rgb(0xf6f4ef)); return out; }
        if (stamp({0, ((yUp - .07f * hs) + (yLow + .045f * hs)) * .5f, j[CHEST].z - .16f * hs}, {0, 0, -1}, u, v)) {   // on the back's surface
            const float H = .1f * hs, st = .0095f * hs, ol = .0055f * hs;
            for (int L = 0; L < 2; L++) {
                int hit = knitLetter(L ? 'I' : 'A', u - (L ? .05f : -.035f) * hs, v, H, st, ol);
                if (hit == 2) { put(L ? rgb(0xc8202e) : rgb(0x1f8a3b)); return out; }
                if (hit == 1) { put(kCream); return out; }
            }
        }
        if (sleeve) {
            for (int s = 0; s < 2; s++) {
                V3 c = mix(j[s ? RSHOULDER : LSHOULDER], j[s ? RELBOW : LELBOW], .75f);
                V3 f = normalize(V3{s ? -.5f : .5f, .15f, .85f});
                if (stamp(c, f, u, v) && starburst(u, v, .03f * hs, 8) > 0) { put(kGold); return out; }
            }
            // A teal stripe round the upper arm is painted with the cuffs above.
        }
        // Tiny knit snow-dots on the plum ground.
        if (fract(p.y * 34 / hs + .5f * std::floor(p.x * 34 / hs)) < .09f && fract(p.x * 34 / hs) < .09f) put(rgb(0x8e3b6e));
        return out;
    };
}

// --------------------------------------------------------------------------
// Claudia's head (Outfit::realHead), sculpted to the claudia.gallery face sheets: a grown woman's angular face (high,
// flat cheekbones, a slim defined jaw, a small pointed chin, a straight narrow nose, a small defined mouth with a
// cupid's bow), real eyes (blue-grey irises with radial fibres, lids, lashes), dense freckles, and a glossy black
// blunt bob with heavy bangs to the brows, the one streak through the bangs on her right (Christmas red or green) and
// the eight-pointed clay star clip on her left; the thin headset mic along her left cheek. Modelled in centimetres of
// a real head (eye level at kFaceO, +x her left, +z forward), kFaceK metres each, the same in both styles. Skin and
// hair are separate surfaces at about 3 and 4 mm, finer than the body; everything is rigid on the head bone. The
// shader paints the face (freckles, brows, lash line, lips) per pixel in the same frame.

// An eyeball looking down +z: sclera, a blue-grey iris with radial fibres and a lighter collarette, a dark limbal
// ring and the pupil, under a slightly bulging cornea.
MeshData eyeball(V3 c, float r, V3 iris) {
    MeshData m; const int nt = 30, np = 48;
    const V3 sclera = rgb(0xece6de), corner = rgb(0xe0c4bc), pupil = rgb(0x07080a);
    for (int i = 0; i <= nt; i++) {
        float th = PI * std::pow(i / float(nt), 1.6f);
        float bulge = th < .66f ? .065f * sq(std::cos(th / .66f * PI * .5f)) : 0.f;
        for (int j = 0; j <= np; j++) {
            float ph = TAU * float(j % np) / np;
            V3 d{std::sin(th) * std::cos(ph), std::sin(th) * std::sin(ph), std::cos(th)};
            V3 col;
            if (th < .17f) col = pupil;
            else if (th < .53f) {
                float t = (th - .17f) / .36f;
                float fib = .72f + .2f * std::sin(23 * ph + 2.1f * std::sin(7 * ph)) + .14f * std::sin(41 * ph + 1.3f * std::sin(11 * ph) + t * 2);
                col = iris * fib * (1 + .35f * std::exp(-sq((t - .22f) / .09f))) * mix(1.f, .4f, smoothstep(.7f, 1.f, t));
                col = mix(col, pupil, smoothstep(.12f, 0.f, t) * .7f);
            } else if (th < .6f) col = mix(iris * .3f, sclera, smoothstep(.53f, .6f, th));
            else col = mix(sclera, corner, .45f * sq(std::cos(ph)) * smoothstep(.9f, 1.5f, th));
            m.add(c + d * (r * (1 + bulge)), d, P(col, M_EYE));
        }
    }
    for (int i = 0; i < nt; i++) for (int j = 0; j < np; j++) {
        uint32_t a = uint32_t(i * (np + 1) + j), b = a + np + 1; m.quad(a, b, b + 1, a + 1);
    }
    return m;
}

// A flat star with eight rounded points (her clip), lying on the surface at c with normal n, one point toward up.
MeshData starClip(V3 c, V3 n, V3 up, float rOut, float rIn, float thick, Paint p) {
    MeshData m; V3 u = normalize(up - n * dot(up, n)), v = cross(n, u);
    const int N = 96;
    auto rad = [&](float a) { return rIn + (rOut - rIn) * std::pow(.5f + .5f * std::cos(8 * a), 1.8f); };
    for (int side = 0; side < 2; side++) {
        V3 off = n * (side ? thick : 0.f), nn = side ? n : n * -1.f;
        uint32_t ctr = m.add(c + off, nn, p), base = uint32_t(m.v.size());
        for (int k = 0; k < N; k++) { float a = TAU * k / N; m.add(c + off + (u * std::cos(a) + v * std::sin(a)) * rad(a), nn, p); }
        for (int k = 0; k < N; k++) m.tri(ctr, base + uint32_t(k), base + uint32_t((k + 1) % N));
    }
    uint32_t base = uint32_t(m.v.size());
    for (int k = 0; k < N; k++) {
        float a = TAU * k / N; V3 rd = u * std::cos(a) + v * std::sin(a);
        m.add(c + rd * rad(a), rd, p); m.add(c + n * thick + rd * rad(a), rd, p);
    }
    for (int k = 0; k < N; k++) { uint32_t a = base + uint32_t(2 * k), b = base + uint32_t(2 * ((k + 1) % N)); m.quad(a, b, b + 1, a + 1); }
    return m;
}

V3 catmull(V3 a, V3 b, V3 c, V3 d, float t) {
    float t2 = t * t, t3 = t2 * t;
    return (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * t2 + (b * 3 - a - c * 3 + d) * t3) * .5f;
}

// Claudia's face frame: her eye level in bind space and metres per centimetre of a real head, the Storybook head
// size (computed as buildHuman does for the Woman bind) in both styles. shaders/scene.hlsl paints her face (M_SKINFINE)
// in the same frame, and the eye openings are the same ellipse (half width, half height): keep the three in sync.
const V3 kFaceO{0, 1.6492f, .0622f};
const float kFaceK = .012796f;
const V2 kEyeOpen{1.48f, .58f};

MeshData realHead(const Outfit& o) {
    const V3 hc = kFaceO; const float k = kFaceK;
    auto at = [&](float x, float y, float z) { return hc + V3{x, y, z} * k; };
    auto rd = [&](float x, float y, float z) { return V3{x, y, z} * k; };
    auto cut = [](SdfPrim& p) { p.subtract = true; };
    MeshData out;

    // ---------------------------------------------------------------- skin
    SdfModel sk; sk.cell = .24f * k;
    const Paint skin = P(o.skin, M_SKINFINE);
    auto E = [&](float x, float y, float z, float rx, float ry, float rz, float b, Q rot = {}) -> SdfPrim& {
        return sk.ellipsoid(at(x, y, z), rd(rx, ry, rz), HEAD, skin, b * k, rot);
    };
    auto C = [&](V3 a, V3 b, float ra, float rb, float bl) -> SdfPrim& {
        return sk.capsule(at(a.x, a.y, a.z), at(b.x, b.y, b.z), ra * k, rb * k, HEAD, skin, bl * k);
    };
    E(0, 2.f, -.6f, 7.f, 9.8f, 9.3f, 0);                 // cranium
    E(0, 4.2f, 3.2f, 5.8f, 5.4f, 5.9f, 1.2f);            // forehead
    E(0, 2.15f, 7.4f, 5.f, 1.25f, 1.75f, .8f);           // a soft brow ridge
    E(0, -4.2f, 5.6f, 3.9f, 3.4f, 3.4f, 2.f);            // mid-face
    E(0, -6.8f, 7.6f, 2.6f, 1.8f, 1.6f, 1.6f);           // round the mouth
    E(0, -9.f, 7.4f, 2.1f, 1.4f, 1.45f, 1.f);            // chin
    E(0, -9.7f, 7.1f, 1.4f, .7f, 1.15f, .8f);            // its small point
    E(0, -8.3f, 3.5f, 3.2f, 1.5f, 3.2f, 1.f);            // under the chin
    C({0, -8.f, -1.6f}, {0, -12.5f, -2.f}, 3.8f, 3.8f, 2.f);   // neck, inside the body's own below the jaw
    for (int s = -1; s <= 1; s += 2) {
        float x = float(s);
        E(x * 4.6f, -1.4f, 5.3f, 2.1f, 1.35f, 2.f, .9f);                             // high, flat cheekbones
        C({x * 4.9f, -1.2f, 4.6f}, {x * 6.3f, -.9f, .5f}, 1.1f, .9f, .9f);             // zygomatic arch
        E(x * 3.3f, -4.4f, 5.6f, 2.1f, 2.3f, 2.1f, 2.2f);                            // smooth cheeks under the bones
        C({x * 4.7f, -1.6f, -.3f}, {x * 4.2f, -6.4f, 1.3f}, 1.2f, 1.15f, 1.f);          // ramus
        C({x * 4.2f, -6.4f, 1.3f}, {x * 1.5f, -9.f, 6.6f}, 1.15f, .95f, 1.f);           // a slim, defined jaw narrowing to the chin
    }
    // Nose: a narrow straight bridge, a small, slightly upturned rounded tip, small nostrils.
    C({0, 1.2f, 8.55f}, {0, -3.f, 10.55f}, .45f, .62f, .45f);
    E(0, -3.45f, 10.6f, .8f, .72f, .8f, .35f);
    C({0, -3.95f, 10.f}, {0, -4.65f, 9.35f}, .3f, .28f, .3f);
    for (int s = -1; s <= 1; s += 2) {
        float x = float(s);
        E(x * .95f, -3.95f, 9.25f, .5f, .45f, .56f, .8f);                             // alae
        C({x * .6f, -.5f, 8.4f}, {x * .95f, -3.3f, 9.2f}, .32f, .32f, 1.f);            // sides of the nose
    }
    // A small defined mouth, closed, the lower lip fuller.
    E(0, -6.45f, 8.95f, 2.25f, .68f, .72f, .35f);
    E(0, -7.62f, 8.72f, 1.9f, .74f, .86f, .35f);
    for (int s = -1; s <= 1; s += 2) {
        float x = float(s);
        cut(E(x * 3.1f, .35f, 8.3f, 2.f, 1.45f, 1.5f, .7f));                           // orbits
        cut(E(x * .52f, -4.4f, 9.55f, .26f, .15f, .4f, .12f));                         // nostrils
        cut(E(x * 2.35f, -7.05f, 8.55f, .25f, .18f, .3f, .12f));                       // mouth corners
    }
    cut(E(0, -5.6f, 9.75f, .32f, .55f, .3f, .4f));                                     // the philtrum's groove
    cut(E(0, -7.02f, 9.7f, 2.4f, .055f, 1.5f, .07f));                                  // between the lips
    cut(E(0, -8.3f, 9.05f, 1.5f, .35f, .5f, .5f));                                     // under the lower lip
    // Lids over the eyeballs (rigid, below), slightly hooded, with the almond opening cut through them (kEyeOpen; the
    // shader paints the lash line round the same ellipse).
    const float eyeR = 1.2f;
    for (int s = -1; s <= 1; s += 2) {
        float x = float(s);
        E(x * 3.1f, .15f, 6.6f, eyeR + .18f, eyeR + .16f, eyeR + .16f, .3f);
        C({x * 2.f, 1.05f, 7.75f}, {x * 4.3f, .95f, 7.15f}, .3f, .3f, .4f);
    }
    for (int s = -1; s <= 1; s += 2) cut(E(float(s) * 3.1f, .1f, 8.25f, kEyeOpen.x, kEyeOpen.y, 1.25f, .06f, Q::rz(float(s) * .07f)));
    // Her freckles, brows, lash line, lips and flush are painted per pixel by the shader (M_SKINFINE) in this frame.
    MeshData skinMesh = polygonize(sk);
    appendRigid(out, skinMesh, HEAD);
    for (int s = -1; s <= 1; s += 2) appendRigid(out, eyeball(at(float(s) * 3.1f, .15f, 6.6f), eyeR * k, o.eyes), HEAD);

    // Lashes: tapered dark strips from the upper lid margin, reaching forward and curling up, dense and longer toward
    // the outer corner; short sparse ones below.
    MeshData lash; std::vector<V3> lashDir;
    const Paint lashP = P(rgb(0x0d0b0c), M_HAIRFINE);
    for (int s = -1; s <= 1; s += 2) for (int lower = 0; lower < 2; lower++) {
        const int n = lower ? 14 : 44;
        Rng lr(o.seed * 5u + uint32_t(s + 2) * 17u + uint32_t(lower));
        const float ca = std::cos(s * .07f), sa = std::sin(s * .07f);
        for (int i = 0; i < n; i++) {
            float t = -.92f + 1.84f * (float(i) + lr.range(.2f, .8f)) / float(n), outer = t * float(s);
            float rx = kEyeOpen.x * t, ry = (lower ? -kEyeOpen.y : kEyeOpen.y) * std::sqrt(std::max(0.f, 1 - t * t));
            // From just in front of the eyeball inside the opening, the nearest skin is the lid margin.
            V3 M = sdfProject(sk, at(float(s) * 3.1f + rx * ca - ry * sa, .1f + rx * sa + ry * ca, 7.95f), .02f * k);
            V3 dir = lower ? normalize(V3{.25f * t, -.45f, .9f}) : normalize(V3{.35f * t, .22f, 1});
            float L = (lower ? .2f : .38f + .3f * smoothstep(-.6f, .9f, outer)) * lr.range(.8f, 1.1f) * k;
            V3 P3[3] = {M, M + dir * (L * .55f), M + dir * L + V3{0, (lower ? -.1f : .55f) * L, 0}};
            V3 side = normalize(cross(V3{0, 1, 0}, dir)), nn = normalize(cross(side, dir));
            uint32_t b0 = uint32_t(lash.v.size());
            for (int j = 0; j < 3; j++) {
                float w = mix(.045f, .01f, j / 2.f) * k;
                lash.add(P3[j] - side * w, nn, lashP); lash.add(P3[j] + side * w, nn, lashP);
                lashDir.push_back(dir); lashDir.push_back(dir);
            }
            lash.quad(b0, b0 + 1, b0 + 3, b0 + 2); lash.quad(b0 + 2, b0 + 3, b0 + 5, b0 + 4);
        }
    }
    uint32_t l0 = uint32_t(out.v.size());
    appendRigid(out, lash, HEAD);
    for (size_t i = 0; i < lashDir.size(); i++) setStrand(out.v[l0 + i], lashDir[i]);

    // The thin headset mic: a skin-tone wire from under the hair at her left ear along the cheek to a small capsule
    // beside the corner of her mouth.
    if (o.headsetMic) {
        const Paint micP = P(rgb(0xd6bca2), M_GLOSSY);
        const V3 ctl[] = {{7.2f, -1.2f, .5f}, {6.5f, -3.6f, 3.8f}, {5.6f, -5.5f, 5.9f}, {4.5f, -6.8f, 7.3f}, {3.5f, -7.4f, 8.1f}};
        std::vector<V3> pts;
        for (auto& c : ctl) pts.push_back(sdfProject(sk, at(c.x, c.y, c.z), .22f * k));
        std::vector<V3> fine; std::vector<float> rr;
        for (size_t i = 0; i + 1 < pts.size(); i++) for (int t = 0; t < 6; t++) {
            V3 a = pts[i ? i - 1 : 0], b = pts[i], c2 = pts[i + 1], d = pts[std::min(i + 2, pts.size() - 1)];
            fine.push_back(catmull(a, b, c2, d, t / 6.f)); rr.push_back(.085f * k);
        }
        fine.push_back(pts.back()); rr.push_back(.085f * k);
        MeshData mic; mic.tube(fine, rr, micP, 6);
        V3 dir = normalize(pts.back() - pts[pts.size() - 2]);
        mic.sphere(M4::trs(pts.back() + dir * (.4f * k), fromTo({0, 0, 1}, dir), V3{.34f, .34f, .62f} * k), micP, 12, 8);
        appendRigid(out, mic, HEAD);
    }

    // ---------------------------------------------------------------- hair
    // One column for the crown and the bob (a full, rounded crown, straight sides, ends turning in toward the jaw),
    // the heavy bangs standing off the forehead, the face opening, the blunt one-length ends at the jaw (a touch
    // longer at the front) and the hollow round the neck under them.
    SdfModel hm; hm.cell = .3f * k;
    const Paint hairP = P(o.hair, M_HAIRFINE), streakP = P(o.streak, M_HAIRFINE);
    hm.column(at(0, 2.6f, -.9f), rd(9.4f, 11.2f, 10.5f), 12.2f * k, .1f, HEAD, hairP, 0);
    hm.ellipsoid(at(0, 5.2f, 3.3f), rd(7.6f, 7.2f, 6.9f), HEAD, hairP, 2.f * k);
    cut(hm.box(at(0, -12.5f, 9.f), rd(6.4f, 14.95f, 8.5f), .8f * k, HEAD, hairP, .3f * k));          // the face; the bangs end at the brows
    cut(hm.box(at(0, -15.6f, -.9f), rd(11.f, 6.2f, 12.f), .5f * k, HEAD, hairP, .3f * k, Q::rx(.05f)));  // blunt ends at the jaw
    cut(hm.column(at(0, -3.5f, -1.2f), rd(7.4f, 5.f, 8.2f), 10.f * k, 0, HEAD, hairP, .8f * k));      // hollow round the neck
    Rng wr(o.seed * 13u + 5u);
    for (int i = 0; i < 12; i++) {   // the bangs part into clumps at their ends
        float x = -5.6f + float(i) * 1.02f + wr.range(-.25f, .25f), h = wr.range(.2f, .85f);
        cut(hm.box(at(x, 2.4f + h * .5f, 9.5f), rd(wr.range(.05f, .1f), h * .5f, 2.4f), .05f * k, HEAD, hairP, .05f * k, Q::rz(wr.range(-.15f, .15f))));
    }
    // The streak: one lock through the bangs on her right, from the crown sweeping down across the fringe, widening a
    // little as it goes; its tip lies a little past the bangs toward her right brow.
    auto onHair = [&](float x, float y, float z, float off, V3* nOut = nullptr) { return sdfProject(hm, at(x, y, z), off * k, nOut); };
    const V3 path[] = {onHair(-.4f, 13.6f, 1.5f, 0), onHair(-.9f, 12.1f, 5.6f, 0), onHair(-1.9f, 9.5f, 8.6f, 0), onHair(-3.1f, 6.4f, 10.f, 0),
                       onHair(-4.2f, 3.3f, 10.3f, 0)};
    const float wid[] = {.55f, .7f, .85f, .95f, 1.f};
    for (int i = 0; i + 1 < 5; i++) { auto& b = hm.capsule(path[i], path[i + 1], wid[i] * k, wid[i + 1] * k, HEAD, streakP, 0); b.paintOnly = true; b.priority = .01f; }
    {
        V3 nTip; V3 a = onHair(-4.f, 3.6f, 10.3f, -.25f, &nTip), b = a + normalize(V3{-.45f, -1, 0} - nTip * dot(V3{-.45f, -1, 0}, nTip)) * (1.6f * k);
        hm.capsule(a, b, .42f * k, .12f * k, HEAD, streakP, .25f * k).priority = .01f;
    }
    V3 clipN; V3 clipC = sdfProject(hm, at(8.6f, 4.6f, 3.4f), .02f * k, &clipN);
    MeshData hairMesh = polygonize(hm);
    uint32_t h0 = uint32_t(out.v.size());
    appendRigid(out, hairMesh, HEAD);
    const V3 crown = at(0, 13.4f, -1.8f);   // strands fall from here
    for (size_t i = h0; i < out.v.size(); i++) {
        auto& v = out.v[i]; V3 p{v.p[0], v.p[1], v.p[2]}, n{v.n[0], v.n[1], v.n[2]}, d = p - crown, t = d - n * dot(d, n);
        setStrand(v, length(t) > 1e-5f ? normalize(t) : V3{0, -1, 0});
    }
    // The clip: a small flat eight-pointed star in matte clay, high on her left above the ear.
    appendRigid(out, starClip(clipC, clipN, {0, 1, 0}, 1.25f * k, .62f * k, .26f * k, P(o.clip, M_PAINT)), HEAD);
    return out;
}

// Claudia's realistic hands (Outfit::realHead), matching her sculpted face and skin material (M_SKINFINE) in both
// styles. Built once in canonical local centimetres (+x radial/thumb, +y wrist->fingertips, +z palm/inward) at 2.2 mm
// cell resolution, then mapped symmetrically onto LWRIST (mirrored, winding flipped) and RWRIST. The local basis is
// pulled back from a relaxed hanging-arm pose through the shortest-arc forearm rotation, so the palms face inward when
// walking, forward when waving, and cradle parcels naturally.
MeshData realHands(const Outfit& o, const Bind& j, float hs) {
    SdfModel sk; sk.cell = .20f;
    const Paint skin = P(o.skin, M_SKINFINE);
    auto E = [&](V3 c, V3 r, float bl, Q rot = {}) -> SdfPrim& {
        return sk.ellipsoid(c, r, 0, skin, bl, rot);
    };
    auto C = [&](V3 a, V3 b, float ra, float rb, float bl) -> SdfPrim& {
        return sk.capsule(a, b, ra, rb, 0, skin, bl);
    };

    // Wrist stem (reaches back into the sweater cuff so no gap ever opens) and anatomical wrist oval.
    C({-.65f, -2.6f, -.25f}, {-.75f, .9f, -.10f}, 1.55f, 1.48f, 0.f);
    C({ .65f, -2.6f, -.25f}, { .75f, .9f, -.10f}, 1.55f, 1.48f, 1.2f);
    E({0.f, .6f, -.05f}, {2.45f, 1.55f, 1.55f}, .85f);
    // Subtle ulnar wrist bone on the dorsal-pinky side.
    E({-2.05f, .35f, -.95f}, {.62f, .62f, .52f}, .55f);

    // Palm (metacarpal arch, thenar & hypothenar pads, subtle palm hollow).
    E({0.f, 4.45f, -.05f}, {3.55f, 4.35f, 1.25f}, .95f);
    E({ .05f, 7.35f, -.05f}, {3.45f, 1.65f, 1.15f}, .75f);                 // distal palm / knuckle ridge
    E({ 2.05f, 3.35f,  .72f}, {1.65f, 2.35f, 1.05f}, .75f, Q::rz(-.26f));  // thenar pad (thumb muscle)
    E({-2.15f, 3.35f,  .52f}, {1.25f, 2.50f,  .95f}, .75f, Q::rz( .10f));  // hypothenar pad (pinky heel)
    {
        auto& cup = E({-.05f, 4.75f, 2.10f}, {2.05f, 2.15f, 1.15f}, .55f);
        cup.subtract = true;                                                // gentle palm cup
    }

    // Four slender, gently curled fingers (index, middle, ring, pinky) with 3 phalanges and subtle knuckle swells.
    struct Finger { float x, y, z, splay, l1, l2, l3, r0, r1, r2, r3, a1, a2, a3; };
    const Finger fingers[4] = {
        { 2.55f, 8.35f,  .05f,  .05f, 3.25f, 2.05f, 1.62f, .76f, .64f, .55f, .42f, .18f, .44f, .66f}, // index
        {  .85f, 8.65f, -.05f,  .01f, 3.65f, 2.30f, 1.72f, .78f, .66f, .56f, .43f, .24f, .54f, .78f}, // middle
        { -.90f, 8.25f,  .05f, -.03f, 3.35f, 2.10f, 1.62f, .74f, .62f, .53f, .40f, .30f, .64f, .90f}, // ring
        {-2.55f, 7.55f,  .22f, -.08f, 2.60f, 1.68f, 1.42f, .63f, .53f, .45f, .34f, .36f, .74f, 1.02f}, // pinky
    };
    struct NailSite { V3 tip, dir, dors; float w, l; };
    std::vector<NailSite> nails;
    for (const auto& f : fingers) {
        V3 p0{f.x, f.y, f.z};
        // Knuckle mound on dorsal side + smooth web into palm.
        E(p0 + V3{0, -.25f, -.45f}, {f.r0 * 1.08f, .88f, .82f}, .55f);
        auto stepDir = [&](float a) {
            return normalize(V3{std::sin(f.splay) * std::cos(a), std::cos(f.splay) * std::cos(a), std::sin(a)});
        };
        V3 d1 = stepDir(f.a1), d2 = stepDir(f.a2), d3 = stepDir(f.a3);
        V3 p1 = p0 + d1 * f.l1, p2 = p1 + d2 * f.l2, p3 = p2 + d3 * f.l3;
        C(p0 - d1 * .55f, p1, f.r0, f.r1, .45f);
        C(p1, p2, f.r1, f.r2, .28f);
        C(p2, p3, f.r2, f.r3, .24f);
        V3 dors = normalize(cross(V3{1, 0, 0}, d3));
        if (dors.z > 0) dors = dors * -1.f;
        nails.push_back({p3 - d3 * (f.l3 * .30f) + dors * (f.r3 * .86f), d3, dors, f.r3 * .78f, f.l3 * .56f});
    }

    // Opposable thumb on radial (+x) side.
    V3 t0{2.65f, 2.85f, .65f}, t1{4.25f, 5.45f, 1.50f}, t2{4.95f, 8.10f, 2.30f}, t3{4.65f, 10.25f, 2.75f};
    C(t0, t1, 1.15f, .90f, .60f);
    C(t1, t2, .86f, .74f, .24f);
    C(t2, t3, .72f, .52f, .20f);
    {
        V3 td = normalize(t3 - t2);
        V3 tdors = normalize(V3{.72f, .05f, -.69f} - td * dot(V3{.72f, .05f, -.69f}, td));
        nails.push_back({t3 - td * .62f + tdors * .46f, td, tdors, .44f, 1.05f});
    }

    // Subtle anatomical skin warmth on fingertips, palm pads, and knuckles (keeps M_SKINFINE material).
    sk.painter = [skin](V3 p, V3 n, const Paint& base) -> Paint {
        Paint out = base;
        float tip = smoothstep(11.8f, 15.8f, p.y) * .45f + smoothstep(3.8f, 4.9f, p.x) * smoothstep(8.2f, 10.3f, p.y) * .40f;
        float palmWarm = smoothstep(.2f, 1.1f, n.z) * smoothstep(.5f, 6.5f, p.y) * .35f;
        float knuck = std::exp(-sq((p.y - 8.3f) / 1.1f)) * smoothstep(.2f, .9f, -n.z) * .28f;
        float blush = clamp(tip + palmWarm + knuck, 0.f, .65f);
        out.color = mix(skin.color, skin.color * V3{1.03f, .86f, .83f}, blush);
        return out;
    };

    MeshData canon = polygonize(sk);

    // Delicate curved oval fingernails on the dorsal tip of each digit.
    const Paint nailP = P(rgb(0xf4dcd4), M_GLOSSY);
    for (const auto& ns : nails) {
        V3 sideV = normalize(cross(ns.dir, ns.dors));
        const int nu = 8, nv = 6;
        uint32_t base = uint32_t(canon.v.size());
        for (int iv = 0; iv <= nv; iv++) {
            float fv = (iv / float(nv)) * 2.f - 1.f;           // -1..1 across nail width
            for (int iu = 0; iu <= nu; iu++) {
                float fu = (iu / float(nu)) * 2.f - 1.f;       // -1..1 along nail length
                // Oval outline tapering at cuticle (-1) and rounded free edge (+1).
                float rad = std::sqrt(std::max(0.f, 1.f - fu * fu * .88f));
                float u = fu * ns.l * .5f, v = fv * rad * ns.w;
                float arch = (.10f - .16f * fv * fv - .04f * fu * fu);
                V3 pos = ns.tip + ns.dir * u + sideV * v + ns.dors * arch;
                V3 nn = normalize(ns.dors + sideV * (fv * .35f) + ns.dir * (fu * .12f));
                canon.add(pos, nn, nailP);
            }
        }
        for (int iv = 0; iv < nv; iv++) for (int iu = 0; iu < nu; iu++) {
            uint32_t a = base + uint32_t(iv * (nu + 1) + iu), b = a + nu + 1;
            canon.quad(a, a + 1, b + 1, b);
        }
    }

    MeshData out;
    const float k = .0082f * hs;   // 1 cm of real hand (~14.1 cm wrist crease to middle fingertip)
    for (int side = 0; side < 2; side++) {
        const int el = side ? RELBOW : LELBOW, wr = side ? RWRIST : LWRIST;
        const V3 along = normalize(j[wr] - j[el]);
        Q qInv = fromTo(along, V3{0, -1, 0}).conj();
        const V3 thumb = normalize(qInv.rotate(V3{0, 0, 1}));
        const V3 palm  = normalize(qInv.rotate(V3{side ? 1.f : -1.f, 0, 0}));
        const V3 O = j[wr] + along * (.008f * hs);
        // Basis [thumb, along, palm] has det = -1 on left (side == 0), +1 on right (side == 1).
        const bool mirror = (side == 0);
        MeshData hm;
        hm.v.resize(canon.v.size());
        for (size_t i = 0; i < canon.v.size(); i++) {
            const Vertex& s = canon.v[i];
            Vertex d = s;
            V3 p = O + thumb * (s.p[0] * k) + along * (s.p[1] * k) + palm * (s.p[2] * k);
            V3 n = normalize(thumb * s.n[0] + along * s.n[1] + palm * s.n[2]);
            d.p[0] = p.x; d.p[1] = p.y; d.p[2] = p.z;
            d.n[0] = n.x; d.n[1] = n.y; d.n[2] = n.z;
            hm.v[i] = d;
        }
        hm.i = canon.i;
        if (mirror) {
            for (size_t i = 0; i + 2 < hm.i.size(); i += 3) std::swap(hm.i[i + 1], hm.i[i + 2]);
        }
        appendRigid(out, hm, wr);
    }
    return out;
}

// Sculpted warm winter knit mittens for Claudia (Outfit::realHead && mittensOn): cozy rounded mitten pouch,
// distinct opposable thumb gusset, and ribbed knit cuff with a festive red/green stripe matching her streak.
MeshData realMittens(const Outfit& o, const Bind& j, float hs) {
    SdfModel mt;
    mt.cell = .26f;
    mt.weightSharpness = 1.f;
    const Paint bodyP = P(o.mittens, M_KNIT);
    const Paint cuffP = P(o.coat, M_KNIT);
    const Paint trimP = P(o.hairStreak ? o.streak : rgb(0xc4161c), M_KNIT);
    auto E = [&](V3 c, V3 r, float bl, Paint p, Q rot = {}) -> SdfPrim& {
        return mt.ellipsoid(c, r, 0, p, bl, rot);
    };
    auto C = [&](V3 a, V3 b, float r0, float r1, float bl, Paint p) -> SdfPrim& {
        return mt.capsule(a, b, r0, r1, 0, p, bl);
    };
    // Ribbed knit cuff overlapping cleanly into the sweater wrist (y = -3.0..2.2 cm).
    C({0.f, -2.8f, 0.f}, {0.f, 1.9f, 0.f}, 3.15f, 3.35f, .55f, cuffP);
    mt.torus({0.f, 0.45f, 0.f}, 3.25f, .62f, 0, trimP, .25f).priority = .01f;
    // Main plush mitten pouch (gentle ergonomic curve toward palm +z).
    E({0.f, 5.8f, 0.25f}, {4.35f, 4.95f, 2.25f}, .95f, bodyP);
    E({0.f, 10.2f, 1.15f}, {3.85f, 3.35f, 2.05f}, .95f, bodyP, Q::rx(0.28f));
    // Opposable thumb gusset on radial (+x) side.
    C({2.55f, 3.6f, 0.85f}, {5.15f, 7.65f, 2.15f}, 1.78f, 1.45f, .65f, bodyP);
    // Subtle fair-isle knit stripe & snowflakes across the back of the mitten.
    V3 mCol = o.mittens, stripe = o.hairStreak ? o.streak : rgb(0xc4161c), cream = rgb(0xf4efe2);
    mt.painter = [mCol, stripe, cream](V3 p, V3 n, const Paint& base) -> Paint {
        if (base.mat != M_KNIT || length(base.color - mCol) > .025f) return base;
        Paint out = base;
        if (p.y > 2.4f && p.y < 3.65f) {
            float zig = std::fabs(fract(std::atan2(p.x, p.z) * 3.8f) - .5f) * 2.f;
            out.color = (p.y - 2.4f) / 1.25f < zig ? cream : stripe;
            return out;
        }
        if (n.z < -.15f && snowflake(p.x * .08f, (p.y - 7.3f) * .08f, .24f)) out.color = cream;
        return out;
    };
    MeshData canon = polygonize(mt);
    MeshData out;
    const float k = .0084f * hs;
    for (int side = 0; side < 2; side++) {
        const int el = side ? RELBOW : LELBOW, wr = side ? RWRIST : LWRIST;
        const V3 along = normalize(j[wr] - j[el]);
        Q qInv = fromTo(along, V3{0, -1, 0}).conj();
        const V3 thumb = normalize(qInv.rotate(V3{0, 0, 1}));
        const V3 palm  = normalize(qInv.rotate(V3{side ? 1.f : -1.f, 0, 0}));
        const V3 O = j[wr] + along * (.005f * hs);
        const bool mirror = (side == 0);
        MeshData hm;
        hm.v.resize(canon.v.size());
        for (size_t i = 0; i < canon.v.size(); i++) {
            const Vertex& s = canon.v[i];
            Vertex d = s;
            V3 p = O + thumb * (s.p[0] * k) + along * (s.p[1] * k) + palm * (s.p[2] * k);
            V3 n = normalize(thumb * s.n[0] + along * s.n[1] + palm * s.n[2]);
            d.p[0] = p.x; d.p[1] = p.y; d.p[2] = p.z;
            d.n[0] = n.x; d.n[1] = n.y; d.n[2] = n.z;
            hm.v[i] = d;
        }
        hm.i = canon.i;
        if (mirror) {
            for (size_t i = 0; i + 2 < hm.i.size(); i += 3) std::swap(hm.i[i + 1], hm.i[i + 2]);
        }
        appendRigid(out, hm, wr);
    }
    return out;
}

// General procedural ugly Christmas sweater & textured festive coat painter (bind space).
std::function<Paint(V3, V3, const Paint&)> wardrobePainter(const Bind& j, float hs, const Outfit& o, uint8_t clothM) {
    const V3 mainC = o.coat, c1 = o.patternCol1, c2 = o.patternCol2, c3 = o.patternCol3;
    const SweaterPattern sp = o.sweaterPattern;
    const CoatStyle cs = o.coatStyle;
    const float pelvY = j[PELVIS].y, shoY = j[LSHOULDER].y, shoX = std::fabs(j[LSHOULDER].x), cz = j[CHEST].z;
    return [=](V3 p, V3, const Paint& base) -> Paint {
        if (base.mat != clothM || length(base.color - mainC) > .03f) return base;
        Paint out = base;
        float h = (p.y - (pelvY - .06f * hs)) / std::max(shoY - pelvY + .10f * hs, .15f);
        float phi = std::atan2(p.x, p.z - cz);
        float arc = phi * (.16f * hs);
        bool sleeve = std::fabs(p.x) > shoX * .92f && p.y < shoY + .02f * hs;

        // ---- Ugly Christmas Sweaters
        if (sp != SweaterPattern::None && sp != SweaterPattern::AI) {
            // Ribbed hem & collar fair-isle border on every ugly sweater.
            if (!sleeve && (h < .14f || h > .88f)) {
                float u = h < .14f ? h / .14f : (1.f - h) / .12f;
                float zig = std::fabs(fract(arc / (.038f * hs)) - .5f) * 2.f;
                out.color = u < .25f ? c1 : (u < .72f ? (u < .25f + .47f * zig ? c2 : c1) : c3);
                return out;
            }
            if (sleeve) {
                int sd = p.x > 0 ? 0 : 1;
                V3 E = j[sd ? RELBOW : LELBOW], W = j[sd ? RWRIST : LWRIST];
                float L = length(W - E), t = dot(p - E, W - E) / std::max(L * L, 1e-4f);
                if (t > .72f) { out.color = (int(t * 28) & 1) ? c1 : c2; return out; }
                if (std::fabs(fract(p.y / (.085f * hs)) - .5f) < .14f) out.color = c1;
                return out;
            }
            if (sp == SweaterPattern::FairIsleReindeer) {
                // Classic Nordic zigzag + snowflake band + chest diamonds.
                if (h > .62f && h < .78f) {
                    float bandY = (h - .62f) / .16f;
                    float z1 = std::fabs(fract(arc / (.045f * hs)) - .5f) * 2.f;
                    out.color = (bandY < .16f || bandY > .84f) ? c3 : (bandY < .5f ? (bandY * 2 < z1 ? c1 : c2) : c1);
                    return out;
                }
                if (h > .34f && h < .58f) {
                    float u = (fract(arc / (.11f * hs)) - .5f) * .11f * hs;
                    float v = (h - .46f) * .46f * hs;
                    if (snowflake(u, v, .045f * hs)) { out.color = c1; return out; }
                    if (std::fabs(u) + std::fabs(v) < .02f * hs) { out.color = c3; return out; }
                }
                if (h > .18f && h < .30f) {
                    float dm = std::fabs(fract(arc / (.055f * hs)) - .5f) + std::fabs((h - .24f) / .06f);
                    out.color = dm < .45f ? c2 : dm < .62f ? c1 : mainC;
                }
                return out;
            }
            if (sp == SweaterPattern::SnowflakesTrees) {
                float cellW = .12f * hs;
                float u = (fract(arc / cellW + .5f) - .5f) * cellW;
                float v = (h - .46f) * .46f * hs;
                // Repeating Christmas trees around chest & back.
                float top = .085f * hs, bot = -.075f * hs;
                if (v > bot && v < top) {
                    float hh = (top - v) / (top - bot), tier = fract(hh * 3.f);
                    float half = (.014f + .038f * hh) * (.55f + .45f * tier) * hs;
                    if (std::fabs(u) < half) {
                        uint32_t k = shuffleKey(uint32_t(int(std::floor(u / (.016f * hs))) * 53 + int(std::floor(v / (.016f * hs))) * 97));
                        float cu = fract(u / (.016f * hs)) - .5f, cv = fract(v / (.016f * hs)) - .5f;
                        if ((k & 3) == 0 && cu * cu + cv * cv < .12f) { out.color = (k & 4) ? c3 : rgb(0xc8202e); return out; }
                        out.color = tier < .14f ? c1 : c2; return out;
                    }
                }
                if (starburst(u, v - top - .012f * hs, .022f * hs, 5) > 0) { out.color = c3; return out; }
                // Snowfall dots across background.
                float gu = arc / (.045f * hs), gv = h * 11.f + .5f * std::floor(gu);
                if (sq(fract(gu) - .5f) + sq(fract(gv) - .5f) < .024f) out.color = c1;
                return out;
            }
            if (sp == SweaterPattern::CandyCaneNordic) {
                // Bold diagonal candy-cane stripes + gold divider diamond row.
                if (std::fabs(h - .50f) < .07f) {
                    float dm = std::fabs(fract(arc / (.048f * hs)) - .5f) * 2.f;
                    out.color = std::fabs(h - .50f) / .07f < dm ? c3 : c1;
                    return out;
                }
                float diag = fract(arc / (.085f * hs) + h * 3.2f);
                if (diag < .26f) out.color = c1;
                else if (diag > .50f && diag < .68f) out.color = c2;
                return out;
            }
            if (sp == SweaterPattern::HollyBells) {
                float cellW = .115f * hs;
                float u = (fract(arc / cellW) - .5f) * cellW;
                float v = (fract(h * 3.2f) - .5f) * .13f * hs;
                // Holly berry triad + emerald leaves.
                if (sq(u) + sq(v) < sq(.011f * hs) || sq(u - .013f * hs) + sq(v + .008f * hs) < sq(.009f * hs) || sq(u + .013f * hs) + sq(v + .008f * hs) < sq(.009f * hs)) {
                    out.color = rgb(0xc81c24); return out;
                }
                if (sq((std::fabs(u) - .028f * hs) / (.024f * hs)) + sq((v - .005f * hs) / (.014f * hs)) < 1.f) {
                    out.color = c2; return out;
                }
                if (starburst(u - .05f * hs, v - .045f * hs, .016f * hs, 4) > 0) out.color = c3;
                return out;
            }
            if (sp == SweaterPattern::GingerbreadArgyle) {
                float gu = fract(arc / (.095f * hs)) - .5f, gv = fract(h * 4.5f) - .5f;
                float d = std::fabs(gu) + std::fabs(gv);
                if (std::fabs(d - .5f) < .035f) { out.color = c3; return out; }
                if (d < .46f) {
                    int par = (int(std::floor(arc / (.095f * hs))) + int(std::floor(h * 4.5f))) & 1;
                    out.color = par ? c2 : c1;
                }
                return out;
            }
        }

        // ---- Textured & Structured Winter Coats
        if (cs == CoatStyle::Snowmobile) {
            // Racing-red snowmobile shell: matte-black reinforced shoulder & elbow yokes, silver-white reflective
            // chevron piping across chest & sleeves, and dark waterproof center zipper placket.
            V3 blk = rgb(0x16171a), silver = rgb(0xe4e8ee);
            if (!sleeve && std::fabs(p.x) < .014f * hs && p.z > cz + .04f * hs) { out.color = blk; return out; }
            if (p.y > shoY - .055f * hs) { out.color = blk; return out; }
            if (!sleeve) {
                float chev = .62f - .16f * clamp(std::fabs(p.x) / (.16f * hs), 0.f, 1.f);
                if (std::fabs(h - chev) < .024f) { out.color = silver; return out; }
                if (std::fabs(h - (chev - .045f)) < .034f) { out.color = blk; return out; }
                if (h < .08f) { out.color = blk; return out; }
            } else {
                int sd = p.x > 0 ? 0 : 1;
                V3 S = j[sd ? RSHOULDER : LSHOULDER], E = j[sd ? RELBOW : LELBOW], W = j[sd ? RWRIST : LWRIST];
                float Lu = length(E - S), tu = dot(p - S, E - S) / std::max(Lu * Lu, 1e-4f);
                float Lf = length(W - E), tf = dot(p - E, W - E) / std::max(Lf * Lf, 1e-4f);
                if (std::fabs(tu - .78f) < .16f || tf > .78f) { out.color = blk; return out; }
                if (std::fabs(tu - .55f) < .05f || std::fabs(tf - .68f) < .05f) { out.color = silver; return out; }
            }
            return out;
        }
        if (cs == CoatStyle::PlaidWool) {
            // Authentic winter holiday tartan/plaid wool weave (natural, subdued saturation).
            float ux = fract((sleeve ? p.z : arc) / (.085f * hs));
            float uy = fract(p.y / (.085f * hs));
            bool bx = ux < .24f, by = uy < .24f;
            bool gx = std::fabs(ux - .62f) < .04f, gy = std::fabs(uy - .62f) < .04f;
            if (gx || gy) out.color = mix(mainC, c3, .72f);
            else if (bx && by) out.color = mix(c2, rgb(0x14181e), .45f);
            else if (bx || by) out.color = mix(mainC, c2, .55f);
            return out;
        }
        if (cs == CoatStyle::QuiltedPuffer) {
            // Subtle horizontal insulated baffle shading (natural matte quilted parka).
            float baf = std::sin(p.y / (.075f * hs) * TAU);
            out.color = mainC * (.92f + .10f * baf);
            return out;
        }
        return out;
    };
}
} // namespace

ModelMesh buildHuman(Body body, const Outfit& o, Style style, const Bind* bindIn) {
    StyleK K = styleK(style);
    Bind j = bindIn ? *bindIn : humanBind(body);
    const float hs = (j[HEAD].y - j[LSOLE].y) / 1.54f;
    const bool child = j[HEAD].y < 1.3f && body != Body::Elf;
    const bool elf = body == Body::Elf;
    const bool female = body == Body::Woman;
    SdfModel m; m.cell = std::max(.0075f, K.cell * std::sqrt(hs)) * o.cellScale;
    m.weightSharpness = 1.f / (.016f * hs);
    Rng rng(o.seed);
    const float g = o.girth;
    const float headK = K.head * o.headSize * (child ? (K.story ? 1.18f : 1.08f) : 1.f) * (elf ? 1.12f : 1.f);
    const float bl = K.blend;
    const uint8_t clothM = o.sweater ? M_KNIT : K.cloth;
    Paint coat = P(o.coat, clothM), trousers = P(o.trousers, K.cloth), boots = P(o.boots, M_LEATHER), skin = P(o.skin, M_SKIN);
    Paint mitt = o.mittensOn ? P(o.mittens, M_KNIT) : skin;

    V3 hc = j[HEAD] + V3{0, .072f, .014f} * hs;
    V3 hr = V3{.086f, .104f, .096f} * (hs * headK);
    if (K.story && child) hr.y *= .97f;
    hc.y += (hr.y - .104f * hs) * .55f;  // bigger heads grow upward, not into the chest
    if (o.angular) { hr.x *= .96f; }

    // Blunt bob with heavy bangs: added first so its subtractive cuts shape only the hair.
    // A crown cap over the skull, then a straight-sided curtain that falls vertically from
    // above the ears and is cut flat at the jaw (no inward curl, so it never reads as a helmet).
    if (o.hairStyle == HairStyle::Bob && !o.realHead) {
        Paint hp = P(o.hair, M_HAIR);
        auto& cap = m.ellipsoid(hc + V3{0, .016f * hs, -.012f * hs}, V3{hr.x * 1.1f, hr.y * 1.06f, hr.z * 1.09f}, HEAD, hp, .01f * hs);
        cap.priority = .002f;
        V3 half{hr.x * 1.14f, hr.y * 1.3f, hr.z * .86f};
        float curtainR = std::min(half.x, half.z) * .82f;
        // Tall box: its rounded top hides inside the cap and its rounded bottom lies below the
        // jaw cut, so the visible sides are straight and vertical.
        auto& curtain = m.box(hc + V3{0, -hr.y * .4f, -hr.z * .26f}, half, curtainR, HEAD, hp, .03f * hs);
        curtain.priority = .002f;
        auto& cutJaw = m.box(hc + V3{0, -hr.y * .78f - .25f, 0}, {.4f, .25f, .4f}, .004f * hs, HEAD, hp, .004f * hs);
        cutJaw.subtract = true;
        auto& cutFace = m.box(hc + V3{0, -hr.y * .47f, hr.z * .95f}, V3{hr.x * .9f, hr.y * .7f, hr.z * .62f}, .03f * hs, HEAD, hp, .006f * hs);
        cutFace.subtract = true;
    }

    // ---------------------------------------------------------------- torso
    float shoulderW = std::fabs(j[LSHOULDER].x);
    bool isElf = (body == Body::Elf);
    float swDrape = o.sweater ? 1.12f : 1.0f;  // naturally draping relaxed knit sweaters (Item 5.1)
    V3 chestC{0, mix(j[CHEST].y, j[LSHOULDER].y, .52f), j[CHEST].z - .005f * hs};
    V3 chestR{shoulderW * .9f * g * swDrape, (j[LSHOULDER].y - j[CHEST].y) * .78f + .035f * hs, .118f * hs * g * swDrape};
    if (female) chestR.z *= 1.04f;
    if (K.story) { chestR.x *= 1.04f; chestR.z *= 1.06f; }
    if (body == Body::AdultM && o.beard) { chestR.z *= 1.25f; chestR.x *= 1.08f; } // Santa's round belly
    m.ellipsoid(chestC, chestR, CHEST, coat, .05f * hs * bl).noiseAmp = K.clay;
    float bellyR = (o.beard ? .19f : .136f) * hs * g * (o.sweater ? 1.06f : 1.0f);
    // Keep abdomen capsule bottom high enough that its endcap stays above the crotch (prevents low bulbous rear on adults).
    auto& ab = m.capsule(j[PELVIS] + V3{0, .095f * hs, .01f * hs}, j[CHEST] + V3{0, .02f * hs, 0}, bellyR, bellyR * .96f, PELVIS, coat, .055f * hs * bl, CHEST);
    ab.noiseAmp = K.clay;
    if (o.beard) m.ellipsoid(j[PELVIS] + V3{0, .16f * hs, .06f * hs}, V3{.21f, .2f, .2f} * hs, PELVIS, coat, .08f * hs);
    float hipW = std::fabs(j[LHIP].x) + .052f * hs;
    // Realistic anatomical pelvis & rear contour (Session 15 Item 1.1): compact hip/pelvis with subtle paired left/right
    // gluteal contours matching the clean proportions of the child models, never bulging downward like a diaper.
    Paint pelvP = (o.coatLong || isElf || o.lower == Lower::Robe || o.lower == Lower::Dress) ? coat : (o.sweater ? trousers : coat);
    m.ellipsoid(j[PELVIS] + V3{0, .030f * hs, .005f * hs}, V3{hipW * g * (female ? 1.02f : .96f), .064f * hs, .076f * hs * g}, PELVIS, pelvP, .030f * hs * bl);
    for (int sd = -1; sd <= 1; sd += 2) {
        int hbone = sd < 0 ? LHIP : RHIP;
        V3 gluteC{j[hbone].x * .86f, j[PELVIS].y + .012f * hs, j[PELVIS].z - .018f * hs};
        m.ellipsoid(gluteC, V3{.060f * (female ? 1.07f : .95f), .058f, .054f * (female ? 1.06f : .94f)} * hs * g, hbone, pelvP, .024f * hs * bl);
    }
    // Naturally draping knit sweater overhang using a FLAT-BOTTOMED truncated cone (zero bulbous dome below the ribbed hem!).
    if (o.sweater && !o.coatLong && o.lower != Lower::Robe && o.lower != Lower::Dress) {
        float hemY = j[PELVIS].y - .052f * hs;
        float topR = bellyR * 1.01f, botR = (hipW * 1.04f + .014f * hs) * g;
        auto& drape = m.cone({0, j[CHEST].y - .02f * hs, j[PELVIS].z + .004f * hs}, {0, hemY + .008f * hs, j[PELVIS].z + .004f * hs},
                             topR, botR, PELVIS, coat, .026f * hs, CHEST, .008f * hs);
        drape.priority = .003f; drape.noiseAmp = K.clay + .0015f * hs;
        // Ribbed knit waist hem cuff forming the clean bottom border of the sweater
        auto& rib = m.torus({0, hemY + .014f * hs, j[PELVIS].z + .004f * hs}, botR * .95f, .018f * hs * g, PELVIS, coat, .008f * hs);
        rib.priority = .0045f; rib.noiseAmp = .0012f * hs;
    }
    // Shoulder caps.
    for (int s = 0; s < 2; s++) m.ellipsoid(j[s ? RSHOULDER : LSHOULDER] + V3{0, -.005f * hs, -.005f * hs}, V3{.062f, .06f, .062f} * hs * g * (o.sweater ? 1.08f : 1.0f), s ? RSHOULDER : LSHOULDER, coat, .045f * hs * bl);
    // Decorative flared hanging elf tunic coat skirt: FLAT-BOTTOMED truncated cone + open interior underside so the hem
    // hangs crisp & tailored above the thighs with ZERO bulbous dome below the fur trim (Session 15 Item 1.1)!
    if (isElf && !o.coatLong && o.lower != Lower::Robe && o.lower != Lower::Dress) {
        float bottom = mix(j[LKNEE].y, j[LHIP].y, .30f);
        float rTop = hipW * 1.02f * g, rBot = hipW * 1.38f * g;
        auto& tunic = m.cone({0, j[PELVIS].y + .04f * hs, j[PELVIS].z + .005f * hs}, {0, bottom, j[PELVIS].z + .005f * hs},
                             rTop, rBot, PELVIS, coat, .024f * hs, -1, .008f * hs);
        tunic.exclusive = true; tunic.priority = .003f; tunic.noiseAmp = K.clay;
        // Hollow out interior underside cleanly so the flared elf coat visibly hangs free off the thighs!
        auto& hollow = m.cone({0, j[PELVIS].y - .03f * hs, j[PELVIS].z + .005f * hs}, {0, bottom - .04f * hs, j[PELVIS].z + .005f * hs},
                              rTop * .60f, rBot * .76f, PELVIS, coat, .008f * hs, -1, .006f * hs);
        hollow.subtract = true;
        // Festive scalloped cream/gold trim along the flared elf coat hem with tiny golden jingle bells!
        V3 trimCol = o.coatTrim.x > 0 ? o.coatTrim : rgb(0xf4ead2);
        auto& hemTrim = m.torus({0, bottom + .012f * hs, j[PELVIS].z + .005f * hs}, rBot * .96f, .020f * hs, PELVIS, P(trimCol, M_COTTON), .007f * hs);
        hemTrim.exclusive = true; hemTrim.priority = .005f;
        const int nPts = 8;
        for (int k = 0; k < nPts; k++) {
            float ang = TAU * k / nPts + .22f;
            V3 tip{std::sin(ang) * rBot * 1.00f, bottom - .016f * hs, j[PELVIS].z + .005f * hs + std::cos(ang) * rBot * 1.00f};
            auto& sc = m.ellipsoid(tip + V3{0, .020f * hs, 0}, V3{.028f, .030f, .020f} * hs, PELVIS, P(trimCol, M_FELT), .007f * hs);
            sc.exclusive = true; sc.priority = .0055f;
            auto& bll = m.ellipsoid(tip, V3{.013f, .013f, .013f} * hs, PELVIS, P(rgb(0xe8be46), M_GOLD), .004f * hs);
            bll.exclusive = true; bll.priority = .0065f;
        }
        // Decorative scalloped jester-elf collar draped over the shoulders with tiny golden jingle bells!
        V3 colC{0, j[LSHOULDER].y + .008f * hs, j[CHEST].z};
        auto& colRing = m.torus(colC, .105f * hs * g, .026f * hs, CHEST, P(o.hat.x > 0 ? o.hat : rgb(0xb81a24), M_FELT), .008f * hs, Q::rx(-.10f));
        colRing.priority = .006f;
        for (int k = 0; k < 7; k++) {
            float ang = TAU * k / 7.f;
            V3 cp = colC + V3{std::sin(ang) * .155f * hs * g, -.042f * hs, std::cos(ang) * .135f * hs * g};
            auto& pt = m.ellipsoid(mix(colC, cp, .65f), V3{.032f, .022f, .032f} * hs, CHEST, P(o.hat.x > 0 ? o.hat : rgb(0xb81a24), M_FELT), .007f * hs);
            pt.priority = .0062f;
            auto& cb = m.ellipsoid(cp, V3{.013f, .013f, .013f} * hs, CHEST, P(rgb(0xe8be46), M_GOLD), .004f * hs);
            cb.priority = .0068f;
        }
        // Festive fur cuffs at both wrists
        for (int sd = 0; sd < 2; sd++) {
            int el = sd ? RELBOW : LELBOW, wr = sd ? RWRIST : LWRIST;
            V3 wd = normalize(j[wr] - j[el]);
            auto& cf = m.torus(j[wr] - wd * (.022f * hs), .048f * hs * g, .018f * hs, el, P(trimCol, M_COTTON), .006f * hs, fromTo({0, 1, 0}, wd));
            cf.priority = .0055f;
        }
    }
    // Coat skirt / robe / dress (skinned to the pelvis only) — FLAT-BOTTOMED truncated cone so hems end cleanly with ZERO
    // protruding spherical bulge underneath (Session 15 Item 1.1)!
    if (o.coatLong || o.lower == Lower::Robe || o.lower == Lower::Dress || o.lower == Lower::Skirt) {
        bool full = o.lower == Lower::Robe || o.lower == Lower::Dress;
        float bottom = full ? j[LANKLE].y + .07f * hs : (o.lower == Lower::Skirt ? mix(j[LKNEE].y, j[LHIP].y, .12f) : mix(j[LKNEE].y, j[LHIP].y, o.coatLong ? .42f : .25f));
        float rTop = hipW * .98f, rBot = full ? .255f * hs : .200f * hs;
        Paint pp = (o.lower == Lower::Skirt && !o.coatLong) ? trousers : coat;
        if (o.lower == Lower::Dress || o.lower == Lower::Robe) pp = coat;
        auto& sk = m.cone({0, j[PELVIS].y + .03f * hs, j[PELVIS].z + .012f * hs}, {0, bottom, j[PELVIS].z + .018f * hs},
                          rTop * g, rBot * g, PELVIS, pp, .028f * hs, -1, .009f * hs);
        sk.exclusive = true; sk.noiseAmp = K.clay;
        if (!full) {
            // Hollow underside so adult overcoats & skirts hang naturally open above the legs
            auto& skHollow = m.cone({0, j[PELVIS].y - .03f * hs, j[PELVIS].z + .012f * hs}, {0, bottom - .04f * hs, j[PELVIS].z + .018f * hs},
                                    rTop * g * .62f, rBot * g * .74f, PELVIS, pp, .008f * hs, -1, .006f * hs);
            skHollow.subtract = true;
        }
        if (o.coatLong && o.coatTrim.x > 0) {  // fur hem (Santa / trimmed winter coats)
            auto& hem = m.torus({0, bottom + .012f * hs, j[PELVIS].z + .018f * hs}, rBot * g * .96f, .024f * hs, PELVIS, P(o.coatTrim, M_COTTON), .008f * hs);
            hem.exclusive = true; hem.priority = .004f;
        }
    }
    // Neck (fine skin under a realistic head, so it matches the face in both styles).
    m.capsule({0, j[LSHOULDER].y - .03f * hs, j[CHEST].z}, j[HEAD] + V3{0, .015f * hs, -.005f * hs}, .056f * hs, .05f * hs, CHEST,
              o.realHead ? P(o.skin, M_SKINFINE) : skin, .03f * hs * bl, HEAD);

    // ---------------------------------------------------------------- head
    if (!o.realHead) {   // the stylised head; Claudia's (realHead) is appended after polygonising
        m.ellipsoid(hc, hr, HEAD, skin, .03f * hs * bl).noiseAmp = K.clay * .6f;
        // Jaw / cheeks volume (angular: narrower, defined jaw and cheekbones).
        if (o.angular) {
            m.ellipsoid(hc + V3{0, -hr.y * .42f, hr.z * .2f}, V3{hr.x * .74f, hr.y * .52f, hr.z * .7f}, HEAD, skin, .02f * hs * bl);
            for (int s = -1; s <= 1; s += 2) m.ellipsoid(hc + V3{s * hr.x * .55f, -hr.y * .12f, hr.z * .62f}, V3{.026f, .02f, .03f} * (hs * headK), HEAD, skin, .02f * hs);
            m.ellipsoid(hc + V3{0, -hr.y * .82f, hr.z * .45f}, V3{.03f, .02f, .026f} * (hs * headK), HEAD, skin, .02f * hs);  // chin
        } else {
            m.ellipsoid(hc + V3{0, -hr.y * .38f, hr.z * .18f}, V3{hr.x * .82f, hr.y * .55f, hr.z * .75f}, HEAD, skin, .03f * hs * bl);
        }
        // Nose.
        float noseK = (K.story ? 1.4f : 1.1f) * (o.angular ? .78f : 1.f);
        auto& nose = m.ellipsoid(hc + V3{0, -hr.y * .2f, hr.z * .97f}, V3{.016f, .015f, .018f} * (hs * noseK), HEAD, P(tone(o.skin, .98f) * V3{1, .9f, .88f}, M_SKIN), .012f * hs);
        nose.priority = .002f;
        // Ears.
        for (int s = -1; s <= 1; s += 2) m.ellipsoid(hc + V3{s * hr.x * .96f, -hr.y * .08f, -hr.z * .05f}, V3{.011f, .024f, .017f} * (hs * headK), HEAD, skin, .008f * hs);
        // Rosy cheeks (paint only).
        for (int s = -1; s <= 1; s += 2) {
            auto& ck = m.ellipsoid(hc + V3{s * hr.x * .52f, -hr.y * .3f, hr.z * .78f}, V3{.026f, .02f, .03f} * (hs * headK), HEAD, P(o.skin * (o.angular ? V3{1.02f, .9f, .88f} : V3{1.05f, .78f, .76f}), M_SKIN), 0);
            ck.paintOnly = true; ck.priority = .001f;
        }
        if (o.freckles) {
            Rng fr(o.seed * 31 + 7);
            for (int k = 0; k < 26; k++) {
                float u = fr.range(-1, 1), v = fr.range(-1, 1);
                V3 d = normalize({u * .5f, -.12f + v * .14f, 1});
                V3 c = hc + V3{d.x * hr.x, d.y * hr.y, d.z * hr.z};
                auto& f = m.ellipsoid(c, V3{1, 1, 1} * (.0032f * hs * headK), HEAD, P(o.skin * V3{.9f, .76f, .66f}, M_SKIN), 0);
                f.paintOnly = true; f.priority = .0015f;
            }
        }
        // Hair.
        Paint hairP = P(o.hair, M_HAIR);
        if (o.hairStyle == HairStyle::Bob) {
            if (o.hairStreak) {  // one clay streak through the bangs, on her right (-x)
                auto& st = m.capsule(hc + V3{-hr.x * .3f, hr.y * .86f, hr.z * .55f}, hc + V3{-hr.x * .36f, hr.y * .26f, hr.z * 1.1f}, .0135f * hs, .0135f * hs, HEAD, P(o.streak, M_HAIR), 0);
                st.paintOnly = true; st.priority = .004f;
            }
        } else if (o.hairStyle != HairStyle::Bald) {
            auto& hcap = m.ellipsoid(hc + V3{0, hr.y * .22f, -hr.z * .20f}, V3{hr.x * 1.03f, hr.y * .90f, hr.z * .95f}, HEAD, hairP, .01f * hs);
            hcap.priority = .001f;
            if (o.hairStyle == HairStyle::Long || o.hairStyle == HairStyle::Ponytail) {
                V3 top = hc + V3{0, 0, -hr.z * .55f}, bot = hc + V3{0, -hr.y * (o.hairStyle == HairStyle::Long ? 1.9f : 1.0f), -hr.z * .75f};
                m.capsule(top, bot, hr.x * .9f, hr.x * .7f, HEAD, hairP, .03f * hs, CHEST).priority = .001f;
            }
            if (o.hairStyle == HairStyle::Ponytail && (j[HAIRA].z < j[HEAD].z - .05f)) m.capsule(j[HAIRA], j[HAIRB], .035f * hs, .02f * hs, HAIRA, hairP, .02f * hs, HAIRB);
            if (o.hairStyle == HairStyle::Bun) m.ellipsoid(hc + V3{0, hr.y * .6f, -hr.z * .7f}, V3{.045f, .042f, .045f} * hs, HEAD, hairP, .02f * hs);
            if (o.hairStyle == HairStyle::Curly) for (int k = 0; k < 9; k++) {
                float a = k * .7f; m.ellipsoid(hc + V3{std::sin(a) * hr.x * .9f, hr.y * (.35f + .25f * std::cos(a * 1.7f)), -hr.z * (.2f + .4f * std::fabs(std::cos(a)))}, V3{.035f, .035f, .035f} * hs, HEAD, hairP, .02f * hs);
            }
            if (o.hairStreak) {
                auto& st = m.capsule(hc + V3{hr.x * .5f, hr.y * .9f, hr.z * .3f}, hc + V3{hr.x * 1.0f, -hr.y * 1.2f, -hr.z * .4f}, .028f * hs, .028f * hs, HEAD, P(o.streak, M_HAIR), 0);
                st.paintOnly = true; st.priority = .003f;
            }
        }
    }
    // Beard (Santa).
    if (o.beard) {
        auto& bd = m.ellipsoid(hc + V3{0, -hr.y * .62f, hr.z * .5f}, V3{hr.x * 1.0f, hr.y * .85f, hr.z * .62f}, HEAD, P(rgb(0xf5f3ee), M_COTTON), .02f * hs);
        bd.priority = .002f; bd.noiseAmp = .004f * hs;
        for (int s = -1; s <= 1; s += 2) m.ellipsoid(hc + V3{s * hr.x * .28f, -hr.y * .3f, hr.z * .92f}, V3{.04f, .018f, .02f} * hs, HEAD, P(rgb(0xf8f6f2), M_COTTON), .01f * hs).priority = .003f;
    }

    // ---------------------------------------------------------------- hats
    // Every hat crown sits strictly above its brim/forehead line (never protruding below the brim across the brows or eyes).
    Paint hatP = P(o.hat, o.hatKind == Hat::Santa || o.hatKind == Hat::Elf ? K.cloth : M_KNIT);
    V3 crown = hc + V3{0, hr.y * 1.08f, -hr.z * .12f};
    switch (o.hatKind) {
    case Hat::Beanie: case Hat::Bobble: {
        Q hTilt = Q::rx(-.16f);
        auto& cap = m.ellipsoid(hc + V3{0, hr.y * .58f, -hr.z * .06f}, V3{hr.x * 1.04f, hr.y * .50f, hr.z * 1.03f}, HEAD, hatP, .01f * hs, hTilt);
        cap.priority = .004f;
        auto& rim = m.torus(hc + V3{0, hr.y * .40f, -hr.z * .03f}, hr.x * 1.04f, .022f * hs * headK, HEAD, P(o.hatTrim, M_KNIT), .008f * hs, hTilt);
        rim.priority = .005f;
        if (o.hatKind == Hat::Bobble) m.ellipsoid(crown + V3{0, .03f * hs, 0}, V3{.036f, .034f, .036f} * hs * headK, HEAD, P(o.pompom, M_COTTON), .01f * hs).noiseAmp = .003f * hs;
        break;
    }
    case Hat::Santa: case Hat::Elf: {
        bool santa = o.hatKind == Hat::Santa;
        Q hTilt = Q::rx(-.16f);
        m.ellipsoid(hc + V3{0, hr.y * .60f, -hr.z * .05f}, V3{hr.x * 1.03f, hr.y * .45f, hr.z * 1.02f}, HEAD, hatP, .01f * hs, hTilt).priority = .004f;
        V3 base = hc + V3{0, hr.y * .74f, -hr.z * .07f};
        V3 tip = santa ? hc + V3{hr.x * .25f, hr.y * 1.55f, -hr.z * 1.45f} : hc + V3{0, hr.y * 2.3f, -hr.z * .6f};
        m.capsule(base, mix(base, tip, .55f) + V3{0, santa ? .02f * hs : .03f * hs, 0}, hr.x * .93f, hr.x * .45f, HEAD, hatP, .02f * hs);
        m.capsule(mix(base, tip, .55f) + V3{0, santa ? .02f * hs : .03f * hs, 0}, tip, hr.x * .45f, .012f * hs, HEAD, hatP, .015f * hs);
        auto& brim = m.torus(hc + V3{0, hr.y * .42f, -hr.z * .03f}, hr.x * 1.04f, (santa ? .03f : .022f) * hs * headK, HEAD, P(o.hatTrim, santa ? M_COTTON : M_KNIT), .006f * hs, hTilt);
        brim.priority = .006f; brim.noiseAmp = santa ? .002f * hs : 0;
        break;
    }
    case Hat::Earmuffs: {
        for (int s = -1; s <= 1; s += 2) m.ellipsoid(hc + V3{s * hr.x * 1.0f, -hr.y * .05f, 0}, V3{.03f, .042f, .042f} * hs * headK, HEAD, P(o.hat, M_COTTON), .01f * hs).priority = .005f;
        m.torus(hc + V3{0, hr.y * .1f, 0}, hr.x * 1.04f, .008f * hs, HEAD, P(o.hatTrim, M_GLOSSY), .004f * hs, Q::rx(PI * .5f)).priority = .005f;
        break;
    }
    case Hat::Hood: {
        auto& hd = m.ellipsoid(hc + V3{0, hr.y * .12f, -hr.z * .22f}, V3{hr.x * 1.22f, hr.y * 1.12f, hr.z * 1.08f}, HEAD, coat, .02f * hs);
        hd.priority = .004f;
        auto& rim = m.torus(hc + V3{0, hr.y * .05f, hr.z * .6f}, hr.x * .95f, .025f * hs, HEAD, P(o.hatTrim, M_COTTON), .01f * hs, Q::rx(PI * .5f - .2f));
        rim.priority = .006f;
        break;
    }
    case Hat::Headscarf: {
        auto& hd = m.ellipsoid(hc + V3{0, hr.y * .14f, -hr.z * .18f}, V3{hr.x * 1.16f, hr.y * 1.08f, hr.z * 1.04f}, HEAD, P(o.hat, K.cloth), .02f * hs);
        hd.priority = .004f;
        m.capsule(hc + V3{0, -hr.y * .2f, -hr.z * .7f}, {0, j[LSHOULDER].y - .12f * hs, j[CHEST].z - .1f * hs}, hr.x * 1.05f, .17f * hs, HEAD, P(o.hat, K.cloth), .03f * hs, CHEST).priority = .004f;
        break;
    }
    case Hat::Turban: {
        auto& t1 = m.ellipsoid(hc + V3{0, hr.y * .64f, -hr.z * .06f}, V3{hr.x * 1.22f, hr.y * .56f, hr.z * 1.15f}, HEAD, P(o.hat, K.cloth), .02f * hs, Q::rx(-.14f));
        t1.priority = .004f; t1.noiseAmp = .003f * hs;
        break;
    }
    default: break;
    }

    // ---------------------------------------------------------------- arms
    for (int s = 0; s < 2; s++) {
        int sh = s ? RSHOULDER : LSHOULDER, el = s ? RELBOW : LELBOW, wr = s ? RWRIST : LWRIST;
        V3 dir = normalize(j[wr] - j[el]);
        float slv = o.sweater ? 1.12f : 1.0f;
        m.capsule(j[sh], j[el], .054f * hs * g * slv, .048f * hs * g * slv, sh, coat, .03f * hs * bl, el).noiseAmp = K.clay;
        if (o.realHead) {
            // End Claudia's knitted cuff cleanly at her wrist crease; realHands() emerges from inside it.
            m.capsule(j[el], j[wr] - dir * (.022f * hs), .048f * hs * g * slv, .036f * hs * g * slv, el, coat, .025f * hs * bl, wr).noiseAmp = K.clay;
            if (o.sweater) m.torus(j[wr] - dir * (.028f * hs), .040f * hs * g, .012f * hs, el, coat, .006f * hs, fromTo({0, 1, 0}, dir)).priority = .004f;
        } else {
            m.capsule(j[el], j[wr], .046f * hs * g * slv, .041f * hs * g * slv, el, coat, .025f * hs * bl, wr).noiseAmp = K.clay;
            if (o.sweater) m.torus(j[wr] - dir * (.024f * hs), .044f * hs * g, .013f * hs, el, coat, .006f * hs, fromTo({0, 1, 0}, dir)).priority = .004f;
            // Cuff.
            if (o.coatTrim.x > 0 && o.hatKind == Hat::Santa) m.torus(j[wr] - dir * .02f * hs, .047f * hs, .016f * hs, el, P(o.coatTrim, M_COTTON), .005f * hs, fromTo({0, 1, 0}, dir)).priority = .004f;
            // Mitten / hand.
            float hk = K.hand * hs * o.handSize;
            V3 hcen = j[wr] + dir * (.05f * hk);
            auto& hand = m.ellipsoid(hcen, V3{.036f, .056f, .028f} * hk, wr, mitt, .018f * hs, fromTo({0, 1, 0}, dir) * Q::ry(s ? -.3f : .3f));
            hand.priority = .002f;
            V3 thumbSide = normalize(cross(dir, V3{0, 1, 0})) * (s ? -1.f : 1.f);
            m.ellipsoid(hcen + thumbSide * (.028f * hk) - dir * (.012f * hk) + V3{0, 0, .012f * hk}, V3{.017f, .028f, .017f} * hk, wr, mitt, .012f * hs, fromTo({0, 1, 0}, normalize(dir + thumbSide))).priority = .002f;
        }
    }

    // ---------------------------------------------------------------- legs and boots
    for (int s = 0; s < 2; s++) {
        int hp = s ? RHIP : LHIP, kn = s ? RKNEE : LKNEE, an = s ? RANKLE : LANKLE, so = s ? RSOLE : LSOLE;
        float thick = (o.baggySnowPants ? 1.40f : o.lower == Lower::SnowPants ? 1.15f : o.lower == Lower::Leggings ? .9f : 1.f) * g;
        Paint legP = trousers;
        m.capsule(j[hp] + V3{0, .012f * hs, 0}, j[kn], .078f * hs * thick, .064f * hs * thick, hp, legP, .028f * hs * bl, kn).noiseAmp = K.clay;
        m.capsule(j[kn], j[an] + V3{0, .03f * hs, 0}, .064f * hs * thick, (o.baggySnowPants ? .058f : .046f) * hs * thick, kn, legP, .03f * hs * bl, an).noiseAmp = K.clay;
        if (o.baggySnowPants) {
            // Relaxed knee fabric folds and wide insulated boot-gaiter cuff flaring over winter boots.
            m.torus(j[kn] + V3{0, .015f * hs, .01f * hs}, .072f * hs * g, .024f * hs * g, kn, legP, .018f * hs);
            m.torus(j[an] + V3{0, .085f * hs, .005f * hs}, .074f * hs * g, .026f * hs * g, an, legP, .016f * hs);
        }
        float fk = K.foot * hs;
        V3 sole = j[so];
        float lift = o.skates ? .036f * hs : 0;  // skate blade height under the boot
        Paint bootP = o.skates ? P(o.whiteSkates ? rgb(0xf2efe9) : o.boots, M_LEATHER) : boots;
        V3 toe = sole + V3{0, 0, .075f * fk};
        V3 bc{j[an].x * .5f + sole.x * .5f, sole.y + lift + .045f * fk, (sole.z + j[an].z) * .5f + .012f * fk};
        auto& boot = m.box(bc, V3{.047f, .045f, .1f} * fk, .04f * fk, an, bootP, .02f * hs);
        boot.priority = .003f; (void)toe;
        auto& shaft = m.capsule(j[an] + V3{0, -.01f * hs + lift, 0}, j[an] + V3{0, (o.skates ? .14f : .1f) * hs, -.005f * hs}, .055f * fk, .054f * fk, an, bootP, .015f * hs, kn);
        shaft.priority = .003f;
        if (!o.skates && o.lower != Lower::Robe && o.lower != Lower::Dress) {
            auto& cuff = m.torus(j[an] + V3{0, .1f * hs, -.005f * hs}, .056f * fk, .014f * hs, kn, P(o.coatTrim.x > 0 && o.hatKind == Hat::Santa ? o.coatTrim : tone(o.boots, 1.3f), o.hatKind == Hat::Santa ? M_COTTON : M_LEATHER), .006f * hs);
            cuff.priority = .004f;
        }
    }
    // ---------------------------------------------------------------- structured coat trim (ParkaFurTrim / Snowmobile / DuffelToggle)
    if (!o.sweater && (o.coatStyle == CoatStyle::ParkaFurTrim || o.coatStyle == CoatStyle::QuiltedPuffer)) {
        // Warm shearling/fur parka collar and wrist cuffs.
        V3 nc{0, j[LSHOULDER].y + .018f * hs, j[CHEST].z - .004f * hs};
        auto& furCol = m.torus(nc, .086f * hs * g, .034f * hs, CHEST, P(o.coatTrim, M_COTTON), .012f * hs, Q::rx(-.16f));
        furCol.priority = .005f; furCol.noiseAmp = .003f * hs;
        for (int sd = 0; sd < 2; sd++) {
            int el = sd ? RELBOW : LELBOW, wr = sd ? RWRIST : LWRIST;
            V3 dir = normalize(j[wr] - j[el]);
            m.torus(j[wr] - dir * (.018f * hs), .046f * hs * g, .016f * hs, el, P(o.coatTrim, M_COTTON), .006f * hs, fromTo({0, 1, 0}, dir)).priority = .004f;
        }
    }
    if (!o.sweater && o.coatStyle == CoatStyle::Snowmobile) {
        // High insulated storm collar (the dark snow-skirt hem is painted flush on the lower jacket).
        V3 nc{0, j[LSHOULDER].y + .026f * hs, j[CHEST].z + .004f * hs};
        auto& col = m.torus(nc, .078f * hs * g, .034f * hs, CHEST, P(rgb(0x16171a), K.cloth), .012f * hs, Q::rx(-.12f));
        col.priority = .006f;
    }
    // ---------------------------------------------------------------- scarf
    if (o.scarfOn) {
        V3 nc{0, j[LSHOULDER].y + .012f * hs, j[CHEST].z + .012f * hs};
        auto& wrap = m.torus(nc, .068f * hs, .033f * hs, CHEST, P(o.scarf, M_KNIT), .015f * hs, Q::rx(-.2f));
        wrap.priority = .006f; wrap.noiseAmp = K.clay;
    }
    // ---------------------------------------------------------------- belt / apron / satchel
    if (o.belt) {
        auto& b = m.torus(j[PELVIS] + V3{0, .1f * hs, .02f * hs}, bellyR * 1.02f, .022f * hs, PELVIS, P(rgb(0x1b1512), M_LEATHER), .004f * hs);
        b.priority = .006f; b.exclusive = true;
    }
    if (o.apron) {
        auto& a = m.box(j[PELVIS] + V3{0, .02f * hs, .13f * hs * g}, V3{.15f, .2f, .015f} * hs, .012f * hs, PELVIS, P(o.apronColor, K.cloth), .01f * hs);
        a.priority = .006f; a.exclusive = true;
    }

    if (o.aiSweater || o.sweaterPattern == SweaterPattern::AI) m.painter = aiSweaterPainter(j, hs);
    else if (o.sweaterPattern != SweaterPattern::None || o.coatStyle != CoatStyle::Plain) m.painter = wardrobePainter(j, hs, o, clothM);
    MeshData mesh = polygonize(m);
    if (!o.realHead) {   // the stylised face's eyes, brows and mouth
        float eyeR = (K.story ? .0165f : .0135f) * hs * headK;
        addEyes(mesh, hc, hr, o.eyes, eyeR, K.story, .36f, .01f);
        // Brows and mouth.
        for (int s = -1; s <= 1; s += 2) {
            V3 b0 = hc + V3{s * hr.x * .16f, hr.y * .24f, hr.z * .95f}, b1 = hc + V3{s * hr.x * .52f, hr.y * .27f, hr.z * .8f};
            addTube(mesh, {b0, mix(b0, b1, .5f) + V3{0, .006f * hs, .004f * hs}, b1}, .0045f * hs * headK, P(tone(o.hair, .7f), M_HAIR), HEAD);
        }
        if (!o.beard) {
            std::vector<V3> mouth;
            for (int k = 0; k <= 6; k++) {
                float u = (k / 6.f) * 2 - 1;
                V3 d = normalize({u * (o.angular ? .22f : .28f), -.5f + .09f * u * u, 1});
                mouth.push_back(hc + V3{d.x * hr.x, d.y * hr.y, d.z * hr.z} * (o.angular ? 1.07f : 1.012f));
            }
            addTube(mesh, mouth, .0042f * hs * headK, P(rgb(0x7a2a2a), M_SKIN), HEAD);
        }
    } else {
        auto append = [&](const MeshData& part) {
            uint32_t base = uint32_t(mesh.v.size());
            mesh.v.insert(mesh.v.end(), part.v.begin(), part.v.end());
            for (auto i : part.i) mesh.i.push_back(base + i);
        };
        append(realHead(o));           // the same size and frame in both styles (kFaceO)
        append(o.mittensOn ? realMittens(o, j, hs) : realHands(o, j, hs));
    }
    // Ski goggles (Wreath hanger & Downhill skiers): curved matte frame, panoramic glossy tinted lens & elastic strap.
    if (o.skiGoggles && !o.realHead) {
        MeshData gg;
        const int segs = 16;
        const float gy = hc.y + hr.y * .03f;
        const float gH = hr.y * .32f;
        const float radX = hr.x * 1.09f, radZ = hr.z * 1.11f;
        // Curved panoramic visor lens + upper/lower frame rim wrapping across front face (-62..+62 deg).
        uint32_t lBase = uint32_t(gg.v.size());
        for (int row = 0; row <= 2; row++) {
            float fv = (row / 2.f) * 2.f - 1.f;
            float y = gy + fv * gH * .82f;
            for (int k = 0; k <= segs; k++) {
                float a = mix(-1.05f, 1.05f, k / float(segs));
                // Slight nose-bridge arch along bottom center.
                float bridge = (row == 0) ? gH * .30f * std::exp(-a * a * 8.f) : 0.f;
                V3 pos{hc.x + std::sin(a) * radX, y + bridge, hc.z + std::cos(a) * radZ + .006f * hs};
                V3 nrm = normalize(V3{std::sin(a), fv * .18f, std::cos(a)});
                gg.add(pos, nrm, P(o.goggleLens, M_GLASSORN));
            }
        }
        for (int row = 0; row < 2; row++) for (int k = 0; k < segs; k++) {
            uint32_t a = lBase + uint32_t(row * (segs + 1) + k), b = a + uint32_t(segs + 1);
            gg.quad(a, a + 1, b + 1, b);
        }
        // Matte black outer frame rim (top, bottom, and side temple flanges).
        std::vector<V3> topRim, botRim;
        for (int k = 0; k <= segs; k++) {
            float a = mix(-1.10f, 1.10f, k / float(segs));
            float bridge = gH * .32f * std::exp(-a * a * 8.f);
            topRim.push_back({hc.x + std::sin(a) * (radX + .003f * hs), gy + gH * .92f, hc.z + std::cos(a) * (radZ + .005f * hs)});
            botRim.push_back({hc.x + std::sin(a) * (radX + .003f * hs), gy - gH * .90f + bridge, hc.z + std::cos(a) * (radZ + .005f * hs)});
        }
        gg.tube(topRim, std::vector<float>(topRim.size(), .0095f * hs * headK), P(o.goggleFrame, M_LEATHER), 6);
        gg.tube(botRim, std::vector<float>(botRim.size(), .0095f * hs * headK), P(o.goggleFrame, M_LEATHER), 6);
        for (int sd = -1; sd <= 1; sd += 2) {
            float a = sd * 1.08f;
            V3 p0{hc.x + std::sin(a) * (radX + .003f * hs), gy - gH * .88f, hc.z + std::cos(a) * (radZ + .005f * hs)};
            V3 p1{hc.x + std::sin(a) * (radX + .003f * hs), gy + gH * .88f, hc.z + std::cos(a) * (radZ + .005f * hs)};
            gg.tube({p0, p1}, {.010f * hs * headK, .010f * hs * headK}, P(o.goggleFrame, M_LEATHER), 6);
        }
        // Elastic goggle strap wrapping around the back of the head/beanie.
        std::vector<V3> strap;
        for (int k = 0; k <= 16; k++) {
            float a = mix(1.08f, TAU - 1.08f, k / 16.f);
            strap.push_back({hc.x + std::sin(a) * (hr.x * 1.13f), gy + hr.y * .04f, hc.z + std::cos(a) * (hr.z * 1.13f)});
        }
        gg.tube(strap, std::vector<float>(strap.size(), .014f * hs * headK), P(o.goggleFrame, M_CLOTH), 6);
        appendRigid(mesh, gg, HEAD);
    }
    // Hat bobble (cone hats) and star clip.
    if (o.hatKind == Hat::Santa || o.hatKind == Hat::Elf) {
        bool santa = o.hatKind == Hat::Santa;
        V3 tip = santa ? hc + V3{hr.x * .25f, hr.y * 1.55f, -hr.z * 1.45f} : hc + V3{0, hr.y * 2.3f, -hr.z * .6f};
        MeshData bob; bob.sphere(M4::trs(tip, {}, V3{1, 1, 1} * (.036f * hs * headK)), P(santa ? o.pompom : rgb(0xd9b13b), santa ? M_COTTON : M_GOLD), 12, 8);
        appendRigid(mesh, bob, HEAD);
    }
    if (o.starClip && !o.realHead) {
        // Small flat eight-pointed star clip above the left (+x) ear.
        MeshData star; V3 c = hc + V3{hr.x * 1.2f, hr.y * .42f, hr.z * .05f};
        Q face = fromTo({0, 0, 1}, normalize({1, .15f, .2f}));
        Paint clip = P(o.streak, M_GLOSSY);
        uint32_t ctr = star.add(c + face.rotate({0, 0, .004f * hs}), face.rotate({0, 0, 1}), clip);
        uint32_t base = uint32_t(star.v.size());
        for (int k = 0; k < 16; k++) {
            float a = TAU * k / 16, rr = (k & 1) ? .011f * hs : .024f * hs;
            star.add(c + face.rotate({std::cos(a) * rr * headK, std::sin(a) * rr * headK, 0}), face.rotate(normalize(V3{std::cos(a), std::sin(a), 1.5f})), clip);
        }
        for (int k = 0; k < 16; k++) star.tri(ctr, base + k, base + (k + 1) % 16);
        appendRigid(mesh, star, HEAD);
    }
    // Coat buttons / wooden duffel toggles.
    if (o.coatStyle == CoatStyle::DuffelToggle && !o.sweater) {
        MeshData tog;
        for (int k = 0; k < 3; k++) {
            float y = mix(j[PELVIS].y + .12f * hs, j[LSHOULDER].y - .12f * hs, k / 2.f);
            float z = (y > chestC.y - chestR.y * .5f ? chestC.z + chestR.z : j[PELVIS].z + bellyR) + .008f * hs;
            tog.cylinder(M4::trs({-.028f * hs, y, z}, Q::rz(-PI / 2)), .008f * hs, .008f * hs, .056f * hs, P(rgb(0x6e4726), M_WOOD), 8);
            tog.torus(M4::translate({-.032f * hs, y, z - .002f * hs}), .014f * hs, .0035f * hs, P(rgb(0x2b1d14), M_LEATHER), 8, 5);
        }
        appendRigid(mesh, tog, CHEST);
    } else if (o.coatButtons && !o.sweater) {
        MeshData btn;
        for (int k = 0; k < 3; k++) {
            float y = mix(j[PELVIS].y + .1f * hs, j[LSHOULDER].y - .1f * hs, k / 2.f);
            float z = (y > chestC.y - chestR.y * .5f ? chestC.z + chestR.z : j[PELVIS].z + bellyR) + .004f * hs;
            if (o.beard) z = j[PELVIS].z + .06f * hs + .2f * hs + .004f * hs;
            btn.sphere(M4::trs({0, y, z}, {}, {.011f * hs, .011f * hs, .006f * hs}), P(o.hatKind == Hat::Santa ? rgb(0x161210) : rgb(0xd9b13b), M_GLOSSY), 8, 6);
        }
        appendRigid(mesh, btn, CHEST);
    }
    if (o.belt) {
        MeshData buckle; buckle.box(M4::translate(j[PELVIS] + V3{0, .1f * hs, .02f * hs + bellyR * 1.02f + .018f * hs}), V3{.04f, .03f, .006f} * hs, P(rgb(0xe0b84a), M_GOLD));
        appendRigid(mesh, buckle, PELVIS);
    }
    // Scarf tail(s).
    if (o.scarfOn && o.scarfTail) {
        MeshData tail;
        V3 top{shoulderW * .28f, j[LSHOULDER].y - .01f * hs, j[CHEST].z + chestR.z + .015f * hs};
        int segs = 4; float len = .2f * hs;
        for (int k = 0; k < segs; k++) {
            V3 c = top + V3{.006f * k * hs, -len * (k + .5f) / segs, .006f * hs * k};
            Paint p = o.scarfStripes && (k & 1) ? P(o.scarf2, M_KNIT) : P(o.scarf, M_KNIT);
            tail.roundBox(M4::trs(c, Q::rz(.08f) * Q::rx(-.08f)), V3{.034f, len / segs * .5f, .009f} * 1.f, .006f * hs, p, 2);
        }
        appendRigid(mesh, tail, CHEST);
    }
    // Skate blades (sole points are the blade edge).
    if (o.skates) {
        for (int s = 0; s < 2; s++) {
            int so = s ? RSOLE : LSOLE, an = s ? RANKLE : LANKLE;
            V3 sole = j[so]; float lift = .036f * hs;
            MeshData blade;
            blade.roundBox(M4::translate({sole.x, sole.y + lift * .45f, sole.z - .01f * hs}), {.0025f, lift * .45f, .13f * hs}, .002f, P(rgb(0xd6dbe0), M_STEEL), 2);
            for (int k = -1; k <= 1; k += 2) blade.cylinder(M4::translate({sole.x, sole.y + lift * .5f, sole.z - .01f * hs + k * .07f * hs}), .006f * hs, .006f * hs, lift * .55f, P(rgb(0xb8bec4), M_STEEL), 6);
            appendRigid(mesh, blade, an);
        }
    }
    mesh.computeBounds();
    return {std::move(mesh), j, hs};
}

Outfit claudiaOutfit(unsigned streak) {
    Outfit o;
    o.skin = rgb(0xf0c8b5); o.hair = rgb(0x121116); o.eyes = rgb(0x7891af);
    o.hairStyle = HairStyle::Bob; o.hairStreak = true; o.streak = streak ? rgb(0x17853a) : rgb(0xc01a22); o.starClip = true;
    o.realHead = true; o.headsetMic = true;
    o.hatKind = Hat::None; o.scarfOn = false; o.mittensOn = true; o.mittens = rgb(0x28182e); o.coatButtons = false;
    o.sweater = true; o.aiSweater = true; o.coat = kPlum;
    o.lower = Lower::Leggings; o.trousers = rgb(0x141416); o.boots = rgb(0x1b1919);
    o.freckles = true; o.angular = true; o.cellScale = .62f; o.handSize = .78f; o.seed = 7;
    return o;
}

unsigned claudiaStreak(uint32_t seed) { return shuffleKey(seed ^ 0x5354524bu) & 1u; }

ModelMesh buildClaudia(Style style, int garment, const Bind* bindIn, unsigned streak) {
    if (garment == 0) return buildHuman(Body::Woman, claudiaOutfit(streak), style, bindIn);
    StyleK K = styleK(style);
    Bind j = bindIn ? *bindIn : humanBind(Body::Woman);
    const float hs = (j[HEAD].y - j[LSOLE].y) / 1.54f;
    Paint black = P(rgb(0x141418), K.cloth);
    Paint lining = P(rgb(0x09090b), K.cloth);
    float hipW = std::fabs(j[LHIP].x) + .062f * hs;
    if (garment == 1) {  // realistic open-bottom pleated A-line winter skirt with smooth multi-bone thigh/pelvis skinning
        MeshData mesh;
        const int nU = 60, nV = 14;
        const float yTop = j[PELVIS].y + .052f * hs;
        const float yBot = mix(j[LKNEE].y, j[LHIP].y, .38f);
        const float zc = j[PELVIS].z + .018f * hs;
        const float rx0 = hipW * .94f, rz0 = .120f * hs;
        const float rx1 = hipW * 1.48f, rz1 = .210f * hs;
        const float thick = .0055f * hs;

        auto skinVert = [&](Vertex& vx, float v, float ca) {
            // Smooth multi-bone weights: fitted to PELVIS at waist, draping smoothly with LHIP/RHIP (and slight knee
            // follow at the lowest hem) so the skirt flares and swings naturally during skating lunges and strides.
            float hipShare = smoothstep(.10f, .86f, v) * .80f;
            float leftFrac = smoothstep(-.36f, .36f, ca);
            float kneeShare = smoothstep(.62f, 1.f, v) * .12f;
            float wP = 1.f - hipShare;
            float wL = hipShare * leftFrac * (1.f - (ca >= 0 ? kneeShare : 0.f));
            float wR = hipShare * (1.f - leftFrac) * (1.f - (ca < 0 ? kneeShare : 0.f));
            float wK = hipShare * (ca >= 0 ? leftFrac : (1.f - leftFrac)) * kneeShare;
            float sum = wP + wL + wR + wK;
            uint8_t ip = uint8_t(std::lround(wP / sum * 255.f));
            uint8_t il = uint8_t(std::lround(wL / sum * 255.f));
            uint8_t ir = uint8_t(std::lround(wR / sum * 255.f));
            int rem = 255 - int(ip) - int(il) - int(ir);
            if (rem < 0) { ip = uint8_t(std::max(0, int(ip) + rem)); rem = 0; }
            vx.b[0] = PELVIS; vx.b[1] = LHIP; vx.b[2] = RHIP; vx.b[3] = uint8_t(ca >= 0 ? LKNEE : RKNEE);
            vx.w[0] = ip; vx.w[1] = il; vx.w[2] = ir; vx.w[3] = uint8_t(rem);
        };

        auto evalRing = [&](float v, float a, float dr, V3& pos, V3& nrm) {
            float ca = std::cos(a), sa = std::sin(a);
            float f = std::pow(v, 1.15f);
            float pAmp = .0135f * hs * v * v;
            float pPhase = 14.f * a + .35f * std::sin(3.f * a);
            float pleat = pAmp * std::sin(pPhase);
            float dPleat = pAmp * std::cos(pPhase) * (14.f + 1.05f * std::cos(3.f * a));
            float rx = mix(rx0, rx1, f) + pleat + dr;
            float rz = mix(rz0, rz1, f) + pleat + dr;
            float y = mix(yTop, yBot, v);
            pos = {ca * rx, y, zc + sa * rz};
            // Tangent along angle a and down profile v for crisp pleated fabric shading.
            V3 dA{-sa * rx + ca * dPleat, 0.f, ca * rz + sa * dPleat};
            float df = 1.15f * std::pow(std::max(v, 1e-4f), 0.15f);
            float drdv = (rx1 - rx0) * df + 2.f * .0135f * hs * v * std::sin(pPhase);
            float dzdv = (rz1 - rz0) * df + 2.f * .0135f * hs * v * std::sin(pPhase);
            V3 dV{ca * drdv, yBot - yTop, sa * dzdv};
            nrm = normalize(cross(dA, dV));
            if (dot(nrm, V3{ca, 0, sa}) < 0) nrm = nrm * -1.f;
        };

        // Outer skirt surface (0..nV), then inner lining surface (0..nV) with flipped normals, joined cleanly at hem.
        uint32_t outBase = uint32_t(mesh.v.size());
        for (int iv = 0; iv <= nV; iv++) {
            float v = iv / float(nV);
            for (int iu = 0; iu <= nU; iu++) {
                float a = TAU * iu / float(nU);
                V3 pos, nrm; evalRing(v, a, 0.f, pos, nrm);
                uint32_t id = mesh.add(pos, nrm, black, PELVIS);
                skinVert(mesh.v[id], v, std::cos(a));
            }
        }
        for (int iv = 0; iv < nV; iv++) for (int iu = 0; iu < nU; iu++) {
            uint32_t a = outBase + uint32_t(iv * (nU + 1) + iu), b = a + uint32_t(nU + 1);
            mesh.quad(a, b, b + 1, a + 1);
        }
        uint32_t inBase = uint32_t(mesh.v.size());
        for (int iv = 0; iv <= nV; iv++) {
            float v = iv / float(nV);
            for (int iu = 0; iu <= nU; iu++) {
                float a = TAU * iu / float(nU);
                V3 pos, nrm; evalRing(v, a, -thick, pos, nrm);
                uint32_t id = mesh.add(pos, nrm * -1.f, lining, PELVIS);
                skinVert(mesh.v[id], v, std::cos(a));
            }
        }
        for (int iv = 0; iv < nV; iv++) for (int iu = 0; iu < nU; iu++) {
            uint32_t a = inBase + uint32_t(iv * (nU + 1) + iu), b = a + uint32_t(nU + 1);
            mesh.quad(a, a + 1, b + 1, b);
        }
        // Closed hem rim joining outer bottom ring to inner bottom ring.
        uint32_t oHem = outBase + uint32_t(nV * (nU + 1));
        uint32_t iHem = inBase + uint32_t(nV * (nU + 1));
        for (int iu = 0; iu < nU; iu++) mesh.quad(oHem + uint32_t(iu), iHem + uint32_t(iu), iHem + uint32_t(iu + 1), oHem + uint32_t(iu + 1));
        mesh.computeBounds();
        return {std::move(mesh), j, hs};
    }
    SdfModel m; m.cell = .0075f; m.weightSharpness = 1.f / (.016f * hs);
    {  // black snow pants
        m.ellipsoid(j[PELVIS] + V3{0, -.005f * hs, .025f * hs}, V3{hipW * 1.1f, .115f * hs, .13f * hs}, PELVIS, black, .05f * hs);
        for (int s = 0; s < 2; s++) {
            int hp = s ? RHIP : LHIP, kn = s ? RKNEE : LKNEE, an = s ? RANKLE : LANKLE;
            m.capsule(j[hp] + V3{0, .02f * hs, 0}, j[kn], .1f * hs, .078f * hs, hp, black, .04f * hs, kn).noiseAmp = K.clay;
            m.capsule(j[kn], j[an] + V3{0, .11f * hs, 0}, .076f * hs, .066f * hs, kn, black, .03f * hs, an).noiseAmp = K.clay;
        }
    }
    MeshData mesh = polygonize(m);
    return {std::move(mesh), j, hs};
}

// ======================================================================== beasts
ModelMesh buildBeast(Beast kind, const BeastLook& L, Style style, const Bind* bindIn) {
    StyleK K = styleK(style);
    Bind j = bindIn ? *bindIn : beastBind(kind);
    SdfModel m; m.cell = .014f; m.weightSharpness = 1.f / .03f;
    MeshData rigidParts[kBones];
    auto fur = [&](V3 c) { return P(c, M_FUR); };
    float bl = K.blend;
    switch (kind) {
    case Beast::Sow: case Beast::Cub: {
        bool cub = kind == Beast::Cub;
        float s = cub ? .78f : 1.f;   // cubs are built on their own bind; thickness factor only
        m.cell = cub ? .011f : .015f;
        V3 hip = (j[9] + j[12]) * .5f, sho = (j[3] + j[6]) * .5f;
        // Body: hindquarters, barrel, shoulders.
        m.ellipsoid({0, hip.y + .02f, hip.z + .02f}, V3{.3f, .31f, .36f} * (cub ? .82f : 1.f), 0, fur(L.coat), .1f * bl).noiseAmp = K.clay * 2;
        m.capsule({0, hip.y + .04f, hip.z + .1f}, {0, sho.y + .02f, sho.z - .02f}, (cub ? .26f : .32f), (cub ? .25f : .31f), 0, fur(L.coat), .12f * bl, 1).noiseAmp = K.clay * 2;
        m.ellipsoid({0, sho.y + .03f, sho.z + .04f}, V3{.28f, .32f, .3f} * (cub ? .85f : 1.f), 1, fur(L.coat), .1f * bl);
        // Belly shade (paint).
        auto& belly = m.ellipsoid({0, (hip.y + sho.y) * .5f - .22f * s, (hip.z + sho.z) * .5f}, V3{.26f, .12f, .55f} * s, 0, fur(L.belly), 0);
        belly.paintOnly = true;
        // Neck and head.
        m.capsule(j[1] + V3{0, .05f, 0}, j[2], (cub ? .19f : .23f), (cub ? .14f : .155f), 1, fur(L.coat), .08f * bl, 2);
        float headK = cub ? (K.story ? 1.22f : 1.1f) : (K.story ? 1.1f : 1.f);
        V3 hc = j[2] + V3{0, .02f, .1f} * s;
        V3 hr = V3{.15f, .14f, .17f} * s * headK;
        m.ellipsoid(hc, hr, 2, fur(L.coat), .05f * bl).noiseAmp = K.clay;
        // Muzzle to the nose site.
        V3 nose = j[17] + (cub ? V3{0, 0, 0} : V3{0, 0, 0});
        if (K.story) nose = hc + (nose - hc) * .85f;
        m.capsule(hc + V3{0, -.02f, .05f} * s, nose - V3{0, .005f, .03f} * s, .095f * s * headK, .06f * s * headK, 2, fur(L.coat), .05f * bl);
        m.ellipsoid(nose + V3{0, .005f, -.005f} * s, V3{.04f, .03f, .03f} * s * headK, 2, P(L.nose, M_GLOSSY), .01f).priority = .01f;
        // Ears.
        for (int sd = -1; sd <= 1; sd += 2) m.ellipsoid(hc + V3{sd * hr.x * .72f, hr.y * .78f, -hr.z * .2f}, V3{.045f, .045f, .03f} * s * headK, 2, fur(L.coat), .02f);
        // Limbs.
        for (int k = 0; k < 4; k++) {
            int a = 3 + k * 3; bool hind = k >= 2;
            float r0 = (hind ? .15f : .125f) * s, r1 = (hind ? .095f : .095f) * s;
            m.capsule(j[a] + V3{0, .06f, 0}, j[a + 1], r0, r1, a, fur(L.coat), .07f * bl, a + 1).noiseAmp = K.clay * 2;
            m.capsule(j[a + 1], j[a + 2] + V3{0, .02f, 0}, r1, .082f * s, a + 1, fur(L.coat), .04f * bl, a + 2);
            auto& paw = m.ellipsoid(j[a + 2] + V3{0, -.035f, .05f} * s, V3{.09f, .06f, .125f} * s, a + 2, fur(L.coat), .04f * bl);
            paw.priority = .002f;
        }
        // Tail.
        m.ellipsoid(j[16], V3{.06f, .06f, .06f} * s, 16, fur(L.coat), .04f);
        // Ugly Christmas vest (cubs): sleeveless knit over the torso, painted per pixel of the mesh with clashing
        // fair-isle borders, a spine of diamonds, snow dots and a big flank motif (a baubled tree on the red vest, a
        // snowflake with a heart on the green one), then tinsel round both openings, bobbles and a jingle bell.
        if (L.sweater) {
            const V3 A{0, hip.y + .03f, hip.z + .14f}, B{0, sho.y + .04f, sho.z + .03f};
            const float R = cub ? .275f : .33f;
            auto& sw = m.capsule(A, B, R, cub ? .27f : .33f, 0, P(L.sweaterColor, M_KNIT), .04f, 1);
            sw.priority = .01f; sw.noiseAmp = .002f;
            const V3 main = L.sweaterColor, accent = L.sweater2, cream = rgb(0xf4efe2), gold = rgb(0xe6b83a);
            const bool treeVest = L.sweaterColor.x > L.sweaterColor.y;   // red vest: tree; green vest: snowflake
            m.painter = [=](V3 p, V3, const Paint& base) -> Paint {
                if (base.mat != M_KNIT || length(base.color - main) > .02f) return base;
                Paint out = base;
                V3 d = B - A; float Ld = length(d), t = dot(p - A, d) / (Ld * Ld);
                V3 q = p - (A + d * clamp(t, 0, 1));
                float phi = std::atan2(q.x, q.y);           // 0 on the spine, +-pi/2 on the flanks, pi under the belly
                float arc = phi * R;                         // around the body, metres
                // Fair-isle borders at both openings: a cream rim, then accent teeth on cream, then a row of dots.
                float rim = t < .5f ? (t + .02f) / .26f : (1.0f - t) / .26f;
                if (rim < 1) {
                    if (rim < .2f) { out.color = cream; return out; }
                    float tooth = std::fabs(fract(arc / .045f) - .5f) * 2;
                    out.color = (rim - .2f) / .55f < tooth ? accent : cream;
                    if (rim > .75f) out.color = fract(arc / .03f) < .5f ? gold : main;
                    return out;
                }
                // Spine: a row of accent diamonds outlined in cream.
                float along = t * Ld;
                if (std::fabs(arc) < .045f) {
                    float dm = std::fabs(fract(along / .07f) - .5f) * .07f + std::fabs(arc);
                    out.color = dm < .026f ? accent : dm < .034f ? cream : main; return out;
                }
                // Flank motif, centred on each side.
                float u = (t - .5f) * Ld, v = (PI / 2 - std::fabs(phi)) * R;   // v: up the flank
                if (treeVest) {
                    float top = .15f, bot = -.1f, h = (top - v) / (top - bot);
                    if (v > bot && v < top) {
                        float tier = fract(h * 3), half = (.03f + .075f * h) * (.55f + .45f * tier);
                        if (std::fabs(u) < half) {
                            uint32_t cell = shuffleKey(uint32_t(int(std::floor(u / .028f)) * 73 + int(std::floor(v / .028f)) * 131 + 7));
                            float cu = fract(u / .028f) - .5f, cv = fract(v / .028f) - .5f;
                            if ((cell & 3) == 0 && cu * cu + cv * cv < .1f) {
                                const V3 balls[] = {rgb(0xc8202e), gold, rgb(0x2a6ad0), cream};
                                out.color = balls[(cell >> 2) & 3]; return out;
                            }
                            out.color = tier < .12f ? cream : rgb(0x1f7a3a); return out;   // snow on each tier's edge
                        }
                    }
                    if (std::fabs(u) < .016f && v < bot && v > bot - .035f) { out.color = rgb(0x6a3e22); return out; }
                    if (starburst(u, v - top - .016f, .034f, 5) > 0) { out.color = gold; return out; }
                } else {
                    if (snowflake(u, v - .015f, .13f)) {
                        float hx = u / .04f, hy = (v - .015f) / .04f + .3f;   // a red heart in the snowflake's heart
                        out.color = sq(hx * hx + hy * hy - 1) * (hx * hx + hy * hy - 1) - hx * hx * hy * hy * hy < 0 ? rgb(0xc8202e) : cream;
                        return out;
                    }
                }
                // Snow dots on the ground, offset every other row.
                float gu = along / .06f, gv = arc / .06f + .5f * std::floor(gu);
                if (sq(fract(gu) - .5f) + sq(fract(gv) - .5f) < .018f) out.color = cream;
                return out;
            };
            // Tinsel round both openings, bobbles along the back and a jingle bell at the chest (rigid on the body bones).
            V3 ax = normalize(B - A), e1{1, 0, 0}, e2 = normalize(cross(ax, e1));
            if (e2.y < 0) e2 = e2 * -1.f;
            for (int ring = 0; ring < 2; ring++) {
                V3 c = A + (B - A) * (ring ? .99f : -.01f);   // on the vest's edges, where the fur comes out
                float rr = R * 1.01f;
                for (int k = 0; k < 40; k++) {
                    float a = TAU * k / 40; V3 dir = e1 * std::sin(a) + e2 * std::cos(a);
                    if (dir.y < -.55f) continue;   // leave the belly and the legs clear
                    V3 at = c + dir * rr;
                    V3 col = k % 3 == 0 ? rgb(0xc8202e) : k % 3 == 1 ? gold : rgb(0x2f9a4a);
                    rigidParts[ring].sphere(M4::trs(at, {}, V3{1, 1, 1} * .015f), P(col, k % 3 == 1 ? M_GOLD : M_GLASSORN), 8, 6);
                }
            }
            const V3 bob[3] = {cream, length(accent - cream) < .05f ? rgb(0xc8202e) : accent, cream};
            for (int k = 0; k < 3; k++) {
                float tk = .2f + .3f * k; V3 at = A + (B - A) * tk + e2 * (R + .025f);
                rigidParts[tk < .5f ? 0 : 1].sphere(M4::trs(at, {}, V3{1, 1, 1} * .045f), P(bob[k], M_COTTON), 12, 8);
            }
            V3 bell = B + ax * (R * .75f) - e2 * (R * .55f);
            rigidParts[1].sphere(M4::trs(bell, {}, V3{1, 1, 1} * .03f), P(gold, M_GOLD), 12, 8);
            rigidParts[1].torus(M4::trs(bell + V3{0, .03f, 0}, {}, {1, 1, 1}), .012f, .004f, P(gold, M_GOLD), 10, 5);
        }
        if (L.santaHat) {
            V3 base = hc + V3{0, hr.y * .75f, -.02f};
            V3 tip = base + V3{-.12f, .26f, -.2f} * s;
            m.capsule(base, tip, hr.x * .72f, .015f, 2, P(rgb(0xc4161c), K.cloth), .03f).priority = .01f;
            m.torus(base + V3{0, -.02f, 0}, hr.x * .75f, .035f, 2, P(rgb(0xf6f3ec), M_COTTON), .01f, Q::rx(-.25f) * Q::rz(.12f)).priority = .012f;
            rigidParts[2].sphere(M4::trs(tip, {}, V3{.045f, .045f, .045f} * s), P(rgb(0xf6f3ec), M_COTTON), 12, 8);
        }
        // Eyes.
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * hr.x * .52f, hr.y * .3f, hr.z * .78f};
            float r = (K.story ? .024f : .018f) * s * headK;
            eyes.sphere(M4::trs(c, {}, {r, r, r * .8f}), P(rgb(0x120d0b), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{-.3f * r, .35f * r, r * .75f}, {}, V3{1, 1, 1} * (r * .25f)), P({3, 3, 3}, M_LAMP), 6, 4);
        }
        rigidParts[2].append(eyes, M4{});
        break;
    }
    case Beast::Hind: case Beast::Calf: {
        // Anatomically faithful Arctic reindeer / caribou (Rangifer tarandus) — see studies/r1/s11/reindeer-study.md:
        // stocky deep-chested barrel, thick lower neck with shaggy creamy-white winter ruff, broad blunt fully-furred
        // velvety pale muzzle, shorter rounded furry ears, broad cloven snowshoe hooves + dewclaws, sweeping C-curve
        // palmated antlers with forward brow shovel, and coarse winter pelage texture (M_REINDEERFUR).
        bool calf = kind == Beast::Calf; float s = calf ? .83f : 1.f;
        m.cell = .0105f * s;
        V3 hip = (j[9] + j[12]) * .5f, sho = (j[3] + j[6]) * .5f;
        auto rfur = [](V3 c) { return P(c, M_REINDEERFUR); };
        V3 brown = rgb(0x7e6a58);
        V3 darkSaddle = rgb(0x645244), silverNeck = rgb(0xcac1b2), creamRuff = rgb(0xe4dccd), paleMuzzle = rgb(0xc2b7a8), legCol = rgb(0x887664);
        // Stocky deep-chested Arctic body: deeper brisket/chest, solid hindquarters.
        m.capsule({0, hip.y + .02f * s, hip.z - .04f * s}, {0, sho.y - .01f * s, sho.z + .04f * s}, .215f * s, .235f * s, 0, rfur(brown), .06f * bl, 1).noiseAmp = K.clay;
        m.ellipsoid({0, hip.y + .01f * s, hip.z - .02f * s}, V3{.185f, .22f, .24f} * s, 0, rfur(brown), .06f * bl);
        m.ellipsoid({0, sho.y + .02f * s, sho.z + .04f * s}, V3{.185f, .255f, .23f} * s, 1, rfur(brown), .06f * bl);
        // Thick muscular lower-carried neck + prominent shaggy creamy-white winter neck ruff/mane.
        m.capsule(j[1] + V3{0, .06f, .02f} * s, j[2] + V3{0, -.05f, -.03f} * s, .155f * s, .100f * s, 1, rfur(silverNeck), .055f * bl, 2);
        auto& ruff = m.capsule(j[1] + V3{0, -.09f, .14f} * s, mix(j[1], j[2], .78f) + V3{0, -.08f, .06f} * s, .125f * s, .082f * s, 1, rfur(creamRuff), .035f, 2);
        ruff.priority = .005f; ruff.noiseAmp = .012f * s;
        // Extra hanging shaggy brisket/throat fringe locks.
        for (int k = 0; k < 4; k++) {
            float tk = .15f + k * .22f;
            V3 a = mix(j[1] + V3{0, -.08f, .16f} * s, j[2] + V3{0, -.12f, .05f} * s, tk);
            m.capsule(a, a + V3{0, -.11f + .02f * k, .03f} * s, .052f * s, .024f * s, 1, rfur(creamRuff), .025f, 2).noiseAmp = .008f * s;
        }
        // Anatomical reindeer head: sturdy cranium, subtle Roman nasal bridge, broad velvety furred muzzle!
        V3 hc = j[2] + V3{0, .005f, .01f} * s;
        V3 noseRaw = length(j[17]) > .01f ? j[17] : j[2] + V3{0, -.138f, .417f} * (calf ? .91f : 1.f);
        V3 nose = mix(hc, noseRaw, .86f);
        float hk = K.story ? 1.10f : 1.f;
        V3 headDir = normalize(nose - hc);
        V3 headUp = normalize(cross(V3{1, 0, 0}, headDir));
        if (headUp.y < 0) headUp = headUp * -1.f;
        m.ellipsoid(hc, V3{.090f, .096f, .118f} * s * hk, 2, rfur(brown), .032f * bl);
        // Cheek/jaw plane + convex Roman bridge tapering smoothly to broad velvety muzzle.
        m.ellipsoid(hc - headUp * (.050f * s * hk) + headDir * (.045f * s * hk), V3{.082f, .072f, .090f} * s * hk, 2, rfur(brown), .028f * bl);
        V3 midBridge = mix(hc, nose, .48f) + headUp * (.016f * s * hk);
        m.capsule(hc + headDir * (.03f * s), midBridge, .076f * s * hk, .062f * s * hk, 2, rfur(brown), .032f * bl);
        m.capsule(midBridge, nose - headDir * (.018f * s), .062f * s * hk, .056f * s * hk, 2, rfur(brown), .028f * bl);
        // Broad, blunt, fully furred reindeer rhinarium/muzzle (smoothly shaded into pale velvet by painter below).
        m.ellipsoid(nose - headDir * (.01f * s), V3{.054f, .048f, .044f} * s * hk, 2,
                    L.redNose ? P(rgb(0xd0101a), M_GLOSSY) : rfur(brown), .016f).priority = .012f;
        // Chin / lower lip + subtle dark nostril slits.
        m.ellipsoid(nose - headDir * (.042f * s) - headUp * (.030f * s), V3{.038f, .026f, .034f} * s * hk, 2, rfur(brown), .014f);
        for (int sd = -1; sd <= 1; sd += 2) {
            auto& nos = m.ellipsoid(nose + V3{sd * .032f * s * hk, 0, 0} + headUp * (.008f * s) - headDir * (.010f * s),
                                    V3{.010f, .008f, .012f} * s * hk, 2, P(rgb(0x282220), M_SKIN), .004f);
            nos.priority = .015f;
        }
        // Shorter, broader, rounded furry Arctic ears (minimizing heat loss).
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 e0 = hc + V3{sd * .068f, .062f, -.032f} * s * hk;
            V3 e1 = e0 + V3{sd * .095f, .046f, -.022f} * s * hk;
            m.ellipsoid(mix(e0, e1, .55f), V3{.058f, .034f, .026f} * s * hk, 2, rfur(brown), .012f, Q::rz(sd * .42f) * Q::ry(-sd * .25f));
            auto& inner = m.ellipsoid(mix(e0, e1, .55f) + V3{0, 0, .012f * s}, V3{.042f, .020f, .012f} * s * hk, 2, rfur(creamRuff), .006f, Q::rz(sd * .42f) * Q::ry(-sd * .25f));
            inner.paintOnly = true; inner.priority = .01f;
        }
        // Sturdy legs with broad cleft snowshoe hooves and rear dewclaws!
        for (int k = 0; k < 4; k++) {
            int a = 3 + k * 3; bool hind = k >= 2;
            m.capsule(j[a] + V3{0, .04f, 0} * s, j[a + 1], (hind ? .102f : .082f) * s, .046f * s, a, rfur(legCol), .05f * bl, a + 1);
            m.capsule(j[a + 1], j[a + 2] + V3{0, .03f, 0} * s, .042f * s, .032f * s, a + 1, rfur(legCol), .02f, a + 2);
            // Pale winter sock ring just above the hoof.
            auto& sock = m.torus(j[a + 2] + V3{0, .018f, 0} * s, .034f * s, .014f * s, a + 2, rfur(creamRuff), .008f);
            sock.priority = .005f;
            // Broad cloven crescent snowshoe hoof (twin splayed toes) + rear dewclaws.
            for (int toe = -1; toe <= 1; toe += 2) {
                auto& hf = m.ellipsoid(j[a + 2] + V3{toe * .021f, -.058f, .026f} * s, V3{.022f, .036f, .046f} * s, a + 2, P(rgb(0x221d1a), M_GLOSSY), .008f);
                hf.priority = .006f;
            }
            for (int dc = -1; dc <= 1; dc += 2) {
                auto& dew = m.ellipsoid(j[a + 2] + V3{dc * .018f, -.018f, -.032f} * s, V3{.010f, .014f, .015f} * s, a + 2, P(rgb(0x28221e), M_GLOSSY), .005f);
                dew.priority = .006f;
            }
        }
        // Perky fluffy Arctic caribou tail extending cleanly proud behind the hindquarters so tail wags read crisply!
        {
            V3 tBase = j[16] + V3{0, -.02f, -.035f} * s;
            V3 tMid  = j[16] + V3{0,  .045f, -.145f} * s;
            V3 tTip  = j[16] + V3{0,  .095f, -.235f} * s;
            auto& tb = m.capsule(tBase, tMid, .052f * s, .046f * s, 16, rfur(creamRuff), .022f * s);
            tb.priority = .012f; tb.noiseAmp = .007f * s;
            auto& tt = m.capsule(tMid, tTip, .046f * s, .026f * s, 16, rfur(creamRuff), .018f * s);
            tt.priority = .012f; tt.noiseAmp = .007f * s;
            // Subtle warm brown dorsal patch at tail base above the snowy white flag
            auto& td = m.ellipsoid(mix(tBase, tMid, .35f) + V3{0, .022f, .01f} * s, V3{.032f, .024f, .052f} * s, 16, rfur(brown), .010f * s);
            td.paintOnly = true; td.priority = .014f;
        }
        // Smooth seasonal Arctic winter coat color zoning via SDF painter (soft face-to-velvet-muzzle transition,
        // warm caribou saddle, silvery neck/shoulders, soft flank stripe, cream belly & rump).
        m.painter = [=, hip = hip, sho = sho, hc = hc, nose = nose, headDir = headDir](V3 p, V3, const Paint& base) -> Paint {
            if (base.mat != M_REINDEERFUR) return base;
            if (length(base.color - creamRuff) < .03f) return base;
            Paint out = base;
            // Head & muzzle: smooth organic blend from warm brown forehead/cheeks into pale velvety caribou muzzle.
            float alongHead = dot(p - hc, headDir) / std::max(length(nose - hc), .05f);
            if (p.z > hc.z - .10f * s && p.y > hc.y - .26f * s) {
                float muz = smoothstep(.42f, .92f, alongHead);
                float browDark = smoothstep(.35f, -.05f, alongHead) * smoothstep(hc.y - .04f * s, hc.y + .06f * s, p.y);
                out.color = mix(mix(brown, darkSaddle, browDark * .55f), paleMuzzle, muz * .88f);
                return out;
            }
            float midY = (hip.y + sho.y) * .5f;
            if (p.z < sho.z + .14f * s && p.z > hip.z - .28f * s && p.y > midY - .26f * s) {
                float rump = smoothstep(hip.z - .08f * s, hip.z - .22f * s, p.z);
                float topSaddle = smoothstep(midY + .02f * s, midY + .18f * s, p.y);
                float belly = smoothstep(midY - .06f * s, midY - .20f * s, p.y);
                float flankStripe = std::exp(-sq((p.y - (midY - .05f * s)) / (.055f * s))) * smoothstep(.08f * s, .16f * s, std::fabs(p.x));
                float shoulderBlaze = smoothstep(sho.z - .18f * s, sho.z + .10f * s, p.z) * (1.f - topSaddle * .7f);
                V3 col = mix(silverNeck, darkSaddle, clamp(topSaddle * .78f + flankStripe * .42f, 0.f, 1.f));
                col = mix(col, creamRuff, clamp(belly * .75f + shoulderBlaze * .48f + rump * .92f, 0.f, 1.f));
                out.color = col;
            }
            return out;
        };
        if (L.collarBells || L.harness) {
            // Festive Christmas-colored reindeer collar (alternating Christmas crimson & holly forest-green with
            // contrasting holiday trim and gleaming golden jingle bells) seated proud over the winter neck ruff!
            const bool greenMain = (L.seed & 1u) != 0u;
            const V3 cMain = greenMain ? rgb(0x1b6e38) : rgb(0xc41820);
            const V3 cTrim = greenMain ? rgb(0xc41820) : rgb(0x1b6e38);
            const V3 neckAx = normalize(j[2] - j[1]);
            const Q colRot = fromTo({0, 1, 0}, neckAx);
            const V3 colCenter = mix(j[1], j[2], .40f) + V3{0, -.020f, .024f} * s;
            const float colR = .148f * s;
            auto& colMain = m.torus(colCenter, colR, .028f * s, 1, P(cMain, M_LEATHER), .008f * s, colRot);
            colMain.priority = .025f; colMain.exclusive = true;
            for (float edge : {-1.f, 1.f}) {
                auto& tr = m.torus(colCenter + neckAx * (edge * .024f * s), colR * 1.01f, .011f * s, 1, P(cTrim, M_CLOTH), .005f * s, colRot);
                tr.priority = .027f; tr.exclusive = true;
            }
            // Five golden jingle bells distributed around the front & sides of the Christmas collar
            V3 sideAx = {1, 0, 0};
            V3 fwdAx = normalize(cross(sideAx, neckAx));
            for (int k = -2; k <= 2; k++) {
                float a = k * .48f;
                V3 ringDir = sideAx * std::sin(a) + fwdAx * std::cos(a);
                V3 bellP = colCenter + ringDir * (colR + .032f * s) - neckAx * (.006f * s);
                rigidParts[1].sphere(M4::trs(bellP, {}, V3{1, 1, 1} * (.025f * s)), P(rgb(0xebc248), M_GOLD), 10, 8);
            }
            if (L.harness) {
                auto& band = m.torus({0, sho.y + .02f, sho.z - .10f * s}, .235f * s, .024f * s, 1, P(cMain, M_LEATHER), .01f * s, Q::rx(PI * .5f));
                band.priority = .022f;
            }
        }
        if (L.antlers && !calf) {
            // Authentic sweeping C-curve caribou antlers with forward-projecting palmated brow shovel, bez tine & palmated crown!
            const Paint antBase = P(rgb(0xbda688), M_ANTLER), antTip = P(rgb(0xd8c8b0), M_ANTLER);
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 b0 = hc + V3{sd * .038f, .078f, -.025f} * s * hk;
                // Sweeping backward-outward-then-forward-upward C-curve main beam:
                V3 b1 = b0 + V3{sd * .095f, .135f, -.135f} * s;
                V3 b2 = b1 + V3{sd * .135f, .195f, -.095f} * s;
                V3 b3 = b2 + V3{sd * .065f, .210f,  .065f} * s;
                V3 b4 = b3 + V3{sd * -.015f, .155f, .145f} * s;
                rigidParts[2].tube({b0, b1, b2, b3, b4}, {.019f * s, .016f * s, .014f * s, .012f * s, .007f * s}, antBase, 7);
                // Signature forward-projecting palmated brow tine ("shovel") overhanging the forehead/nose!
                V3 sh0 = mix(b0, b1, .35f);
                V3 sh1 = sh0 + V3{sd * .018f, .015f, .145f} * s;
                V3 sh2 = sh1 + V3{sd * -.008f, -.018f, .105f} * s;
                rigidParts[2].tube({sh0, sh1, sh2}, {.012f * s, .015f * s, .010f * s}, antBase, 6);
                // Palmated shovel prongs on the brow tine (classic caribou asymmetry: slightly broader on one side).
                for (int p = -1; p <= 1; p++) {
                    V3 tip = sh2 + V3{sd * .005f, p * .038f + .012f, .055f - std::fabs(float(p)) * .012f} * s;
                    rigidParts[2].tube({sh1, mix(sh1, tip, .55f), tip}, {.011f * s, .008f * s, .004f * s}, antTip, 5);
                }
                // Bez tine sweeping forward-upward from mid-beam.
                V3 bz0 = mix(b1, b2, .55f);
                V3 bz1 = bz0 + V3{sd * .045f, .085f, .155f} * s;
                V3 bz2 = bz1 + V3{sd * .015f, .065f, .095f} * s;
                rigidParts[2].tube({bz0, bz1, bz2}, {.012f * s, .009f * s, .005f * s}, antBase, 6);
                rigidParts[2].tube({bz1, bz1 + V3{sd * .02f, .095f, .035f} * s}, {.008f * s, .004f * s}, antTip, 5);
                // Multi-point palmated crown tines along upper beam (b3..b4).
                for (int t = 0; t < 4; t++) {
                    float ft = t / 3.f;
                    V3 c0 = mix(b3, b4, ft);
                    V3 c1 = c0 + V3{sd * (.035f - .025f * ft), .105f + .03f * (t & 1), .055f + .045f * ft} * s;
                    rigidParts[2].tube({c0, mix(c0, c1, .5f) + V3{0, .012f * s, 0}, c1}, {.010f * s, .0075f * s, .0038f * s}, antTip, 5);
                }
            }
        }
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .072f, .014f, .048f} * s * hk; float r = (K.story ? .0175f : .014f) * s;
            eyes.sphere(M4::trs(c, {}, {r * .72f, r, r}), P(rgb(0x140e0b), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{sd * r * .58f, r * .36f, r * .50f}, {}, V3{1, 1, 1} * (r * .22f)), P({3, 3, 3}, M_LAMP), 6, 4);
        }
        rigidParts[2].append(eyes, M4{});
        break;
    }
    case Beast::Donkey: {
        // Realistic Nativity Donkey: sturdy warm grey-dun winter coat (M_REINDEERFUR) with dark dorsal stripe &
        // shoulder cross, pale cream muzzle/eye-rings/belly, long expressive upright ears, short brush mane & tufted tail.
        m.cell = .0105f;
        V3 hip = (j[9] + j[12]) * .5f, sho = (j[3] + j[6]) * .5f;
        auto dfur = [](V3 c) { return P(c, M_REINDEERFUR); };
        const V3 dun = rgb(0x7c746c), dark = rgb(0x2c2622), pale = rgb(0xdad2c4);
        // Compact sturdy donkey barrel, slightly rounded belly & croup.
        m.capsule({0, hip.y + .01f, hip.z - .02f}, {0, sho.y + .01f, sho.z + .02f}, .215f, .21f, 0, dfur(dun), .065f * bl, 1).noiseAmp = K.clay;
        m.ellipsoid({0, hip.y + .02f, hip.z - .01f}, {.19f, .215f, .22f}, 0, dfur(dun), .06f * bl);
        m.ellipsoid({0, sho.y + .02f, sho.z + .03f}, {.185f, .225f, .20f}, 1, dfur(dun), .06f * bl);
        // Sturdy straight neck + short upright dark brush mane along crest.
        m.capsule(j[1] + V3{0, .03f, 0}, j[2] + V3{0, -.04f, -.03f}, .135f, .095f, 1, dfur(dun), .05f * bl, 2);
        auto& mane = m.capsule(j[1] + V3{0, .14f, -.03f}, j[2] + V3{0, .09f, -.05f}, .038f, .032f, 1, P(dark, M_HAIR), .015f, 2);
        mane.priority = .008f; mane.noiseAmp = .007f;
        // Donkey head: sturdy forehead, prominent cheek/jowl, straight nose bridge, broad pale mealy muzzle.
        V3 hc = j[2], nose = j[17];
        V3 dir = normalize(nose - hc), up = normalize(cross(V3{1, 0, 0}, dir));
        if (up.y < 0) up = up * -1.f;
        m.ellipsoid(hc, {.085f, .092f, .105f}, 2, dfur(dun), .03f * bl);
        m.ellipsoid(hc - up * .058f + dir * .035f, {.080f, .072f, .082f}, 2, dfur(dun), .025f * bl);
        m.capsule(hc + dir * .03f, nose - dir * .02f, .068f, .054f, 2, dfur(dun), .025f * bl);
        m.ellipsoid(nose, {.054f, .048f, .046f}, 2, dfur(pale), .015f).priority = .012f;
        for (int sd = -1; sd <= 1; sd += 2) {
            m.ellipsoid(nose + V3{sd * .030f, .006f, -.010f}, {.010f, .009f, .012f}, 2, P(dark, M_SKIN), .004f).priority = .015f;
        }
        // Signature long, expressive upright donkey ears (~28 cm) with pale inner fur and dark tips/rims!
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 e0 = hc + V3{sd * .052f, .075f, -.035f};
            V3 e1 = e0 + V3{sd * .078f, .245f, -.015f};
            m.capsule(e0, mix(e0, e1, .65f), .038f, .032f, 2, dfur(dun), .012f);
            m.capsule(mix(e0, e1, .65f), e1, .032f, .012f, 2, dfur(dark), .010f);
            auto& ein = m.capsule(e0 + V3{0, .02f, .016f}, mix(e0, e1, .82f) + V3{0, 0, .014f}, .022f, .014f, 2, dfur(pale), .008f);
            ein.paintOnly = true; ein.priority = .012f;
        }
        // Sturdy legs & compact dark hooves.
        for (int k = 0; k < 4; k++) {
            int a = 3 + k * 3; bool hind = k >= 2;
            m.capsule(j[a] + V3{0, .04f, 0}, j[a + 1], hind ? .092f : .078f, .046f, a, dfur(dun), .045f * bl, a + 1);
            m.capsule(j[a + 1], j[a + 2] + V3{0, .025f, 0}, .042f, .034f, a + 1, dfur(dun), .02f, a + 2);
            m.capsule(j[a + 2] + V3{0, .02f, 0}, j[a + 2] + V3{0, -.075f, .015f}, .036f, .042f, a + 2, P(rgb(0x24201c), M_GLOSSY), .008f).priority = .006f;
        }
        // Donkey tail with dark tufted switch at bottom.
        m.capsule(j[16], j[16] + V3{0, -.36f, -.06f}, .024f, .018f, 16, dfur(dun), .015f);
        m.ellipsoid(j[16] + V3{0, -.42f, -.07f}, {.034f, .085f, .034f}, 16, P(dark, M_HAIR), .015f).noiseAmp = .006f;
        // Classic donkey markings via SDF painter: dark dorsal stripe, shoulder cross, pale belly & eye rings.
        m.painter = [=, hip = hip, sho = sho, hc = hc](V3 p, V3 n, const Paint& base) -> Paint {
            if (base.mat != M_REINDEERFUR || length(base.color - pale) < .03f || length(base.color - dark) < .03f) return base;
            Paint out = base;
            float midY = (hip.y + sho.y) * .5f;
            // Dorsal stripe along spine + transverse shoulder cross.
            if (p.z < sho.z + .16f && p.z > hip.z - .16f) {
                if (n.y > .45f && std::fabs(p.x) < .032f) { out.color = dark; return out; }
                if (std::fabs(p.z - sho.z) < .034f && p.y > midY - .02f) { out.color = mix(dun, dark, .78f); return out; }
                if (p.y < midY - .12f) { out.color = mix(dun, pale, smoothstep(midY - .12f, midY - .22f, p.y) * .85f); return out; }
            }
            // Pale mealy eye rings.
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 ec = hc + V3{sd * .072f, .015f, .042f};
                if (length(p - ec) < .042f) { out.color = mix(dun, pale, .65f); return out; }
            }
            return out;
        };
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .074f, .014f, .042f}; float r = .0155f;
            eyes.sphere(M4::trs(c, {}, {r * .75f, r, r}), P(rgb(0x16100c), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{sd * r * .55f, r * .35f, r * .50f}, {}, V3{1, 1, 1} * (r * .22f)), P({3, 3, 3}, M_LAMP), 6, 4);
        }
        rigidParts[2].append(eyes, M4{});
        break;
    }
    case Beast::Yeti: {
        m.cell = .016f;
        Paint f = fur(L.coat);
        m.ellipsoid({0, 1.35f, .0f}, V3{.36f, .42f, .3f}, 1, f, .1f * bl).noiseAmp = .01f;
        m.ellipsoid({0, 1.02f, -.02f}, V3{.3f, .3f, .26f}, 0, f, .1f * bl).noiseAmp = .01f;
        m.capsule({0, 1.6f, .05f}, j[2], .16f, .14f, 1, f, .08f, 2);
        V3 hc = j[2] + V3{0, .08f, .06f};
        m.ellipsoid(hc, V3{.15f, .17f, .15f} * (K.story ? 1.12f : 1.f), 2, f, .06f).noiseAmp = .008f;
        auto& face = m.ellipsoid(hc + V3{0, -.03f, .1f}, V3{.1f, .1f, .07f}, 2, P(rgb(0x8fa3b8), M_SKIN), .03f);
        face.priority = .01f;
        // Friendly sculpted Yeti nose, warm gentle smile, rosy cheeks & expressive snowy brow tufts (Item 4.4).
        auto& yNose = m.ellipsoid(hc + V3{0, -.026f, .170f}, V3{.026f, .019f, .022f}, 2, P(rgb(0x7489a0), M_SKIN), .010f);
        yNose.priority = .015f;
        for (int sd = -1; sd <= 1; sd += 2) {
            // Soft nostril dimples & warm friendly brow tufts
            auto& nos = m.ellipsoid(hc + V3{sd * .011f, -.033f, .184f}, V3{.006f, .005f, .006f}, 2, P(rgb(0x4a596c), M_SKIN), .003f);
            nos.priority = .018f;
            auto& brow = m.ellipsoid(hc + V3{sd * .042f, .030f, .156f}, V3{.032f, .015f, .020f}, 2, f, .009f, Q::rz(-sd * .18f));
            brow.priority = .014f;
            auto& dimple = m.ellipsoid(hc + V3{sd * .048f, -.058f, .152f}, V3{.018f, .014f, .014f}, 2, P(rgb(0x9ea0b6), M_SKIN), .008f);
            dimple.paintOnly = true; dimple.priority = .012f;
        }
        // Friendly curved smile arc across lower face
        for (int sm = -3; sm <= 3; sm++) {
            float u = sm / 3.f;
            V3 sp = hc + V3{u * .042f, -.072f + u * u * .014f, .163f - u * u * .013f};
            auto& lip = m.ellipsoid(sp, V3{.011f, .0065f, .008f}, 2, P(rgb(0x3a4252), M_SKIN), .004f);
            lip.priority = .018f;
        }
        // Soft warm lower chin cushion below smile
        auto& chin = m.ellipsoid(hc + V3{0, -.088f, .154f}, V3{.036f, .016f, .018f}, 2, P(rgb(0x889cb2), M_SKIN), .008f);
        chin.priority = .013f;
        for (int k = 0; k < 2; k++) {
            int a = 3 + k * 3;
            m.capsule(j[a] + V3{0, .05f, 0}, j[a + 1], .15f, .12f, a, f, .06f, a + 1).noiseAmp = .01f;
            m.capsule(j[a + 1], j[a + 2] + V3{0, .05f, 0}, .12f, .1f, a + 1, f, .04f, a + 2).noiseAmp = .008f;
            m.ellipsoid(j[a + 2] + V3{0, -.07f, .1f}, V3{.11f, .07f, .2f}, a + 2, P(rgb(0x9fb2c4), M_SKIN), .04f).priority = .004f;
            int b = 9 + k * 3;
            m.capsule({0, 1.56f, -.01f}, j[b], .135f, .12f, 1, f, .07f, b).noiseAmp = .01f;
            m.capsule(j[b], j[b + 1], .12f, .1f, b, f, .05f, b + 1).noiseAmp = .01f;
            m.capsule(j[b + 1], j[b + 2], .1f, .08f, b + 1, f, .04f, b + 2).noiseAmp = .008f;
            m.ellipsoid(j[b + 2] + V3{0, -.07f, .02f}, V3{.07f, .1f, .05f}, b + 2, P(rgb(0x9fb2c4), M_SKIN), .03f).priority = .004f;
        }
        MeshData eyes, lids;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .04f, .0f, .16f}; float r = K.story ? .02f : .015f;
            eyes.sphere(M4::trs(c, {}, {r, r, r * .7f}), P(rgb(0x0e0b0c), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{-.3f * r, .3f * r, .6f * r}, {}, V3{1, 1, 1} * (r * .25f)), P({3, 3, 3}, M_LAMP), 6, 4);
            // Blinking upper eyelid hoods skinned to bone 15 (upstream drops bone 15 by -0.038 * blink(...))!
            lids.sphere(M4::trs(c + V3{0, r * 1.48f, .0035f}, {}, {r * 1.16f, r * 0.96f, r * 0.85f}), P(rgb(0x889cb2), M_SKIN), 10, 8);
        }
        rigidParts[2].append(eyes, M4{});
        rigidParts[15].append(lids, M4{});
        break;
    }
    case Beast::Owl: {
        m.cell = .006f; m.weightSharpness = 1.f / .012f;
        Paint w = P(rgb(0xf4f2ec), M_FEATHER);
        const float hk = K.story ? 1.15f : 1.04f;
        const V3 hc = j[2] + V3{0, .01f, -.02f};
        const V3 hr = V3{.086f, .080f, .082f} * hk;
        m.ellipsoid({0, -.01f, .02f}, {.11f, .145f, .12f}, 0, w, .04f * bl);
        m.ellipsoid(hc, hr, 2, w, .035f * bl);
        // Sculpted owl facial disc brow arches & subtle dark-edged orbital feathering
        for (int sd = -1; sd <= 1; sd += 2) {
            auto& disc = m.ellipsoid(hc + V3{sd * .034f * hk, .008f * hk, hr.z * .84f},
                                     V3{.036f, .034f, .016f} * hk, 2, P(rgb(0xfaf8f2), M_FEATHER), .012f * bl);
            disc.priority = .004f;
        }
        m.ellipsoid({0, -.04f, -.16f}, {.068f, .015f, .098f}, 16, w, .02f);
        for (int k = 0; k < 2; k++) {
            int a = 3 + k * 3;
            auto& up = m.capsule(j[a], j[a + 1], .045f, .035f, a, w, .03f, a + 1);
            up.noiseAmp = .002f;
            m.capsule(j[a + 1], j[a + 2] + (j[a + 2] - j[a + 1]) * .3f, .035f, .012f, a + 1, w, .02f, a + 2);
            // Flight feathers: broad owl wing slab with dark barring & dusky primary tips.
            V3 dir = normalize(j[a + 2] - j[a]);
            auto& vane = m.box(mix(j[a], j[a + 2], .55f) + V3{0, -.005f, -.06f}, {.27f, .008f, .072f}, .006f, a + 1, w, .02f, fromTo({1, 0, 0}, dir * (k ? -1.f : 1.f)));
            vane.bone2 = -1;
            for (int b = 0; b < 4; b++) {
                auto& bar = m.box(mix(j[a], j[a + 2], .3f + b * .2f) + V3{0, 0, -.06f}, {.012f, .04f, .08f}, .004f, a + 1, P(rgb(0x4a4440), M_FEATHER), 0);
                bar.paintOnly = true; bar.priority = .01f;
            }
        }
        for (int b = 0; b < 6; b++) {
            auto& sp = m.ellipsoid({(b % 3 - 1) * .05f, .05f - (b / 3) * .07f, -.1f}, {.012f, .008f, .02f}, 0, P(rgb(0x55504a), M_FEATHER), 0);
            sp.paintOnly = true; sp.priority = .01f;
        }
        // Prominent golden-amber Snowy Owl eyes & curved hooked raptor beak placed cleanly PROUD of the scaled head surface (Session 15 Item 8.1)!
        MeshData face;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .033f * hk, .012f * hk, hr.z * .98f};
            float r = .021f * hk;
            // Charcoal feather eye-ring rim framing the vivid amber iris
            face.sphere(M4::trs(c + V3{0, 0, -.003f * hk}, {}, {r * 1.18f, r * 1.15f, r * .62f}), P(rgb(0x1c1816), M_FEATHER), 12, 8);
            // Bright golden-yellow owl iris
            face.sphere(M4::trs(c, {}, {r, r, r * .72f}), P(rgb(0xf6c424), M_EYE), 14, 10);
            // Glossy black pupil protruding slightly at front
            face.sphere(M4::trs(c + V3{0, 0, r * .55f}, {}, {r * .56f, r * .56f, r * .36f}), P(rgb(0x090909), M_EYE), 10, 8);
            // Crisp specular eye catchlight
            face.sphere(M4::trs(c + V3{-.004f * hk, .005f * hk, r * .88f}, {}, V3{1, 1, 1} * (.0042f * hk)), P({3.f, 3.f, 3.f}, M_LAMP), 6, 4);
        }
        // Curved hooked dark raptor beak (upper bill curving cleanly forward & down between the eyes, plus lower mandible)
        const Paint beakP = P(rgb(0x1e1a18), M_GLOSSY);
        std::vector<V3> upperBill = {
            hc + V3{0, -.003f * hk, hr.z * .88f},
            hc + V3{0, -.007f * hk, hr.z * 1.14f},
            hc + V3{0, -.020f * hk, hr.z * 1.32f},
            hc + V3{0, -.036f * hk, hr.z * 1.35f},
        };
        face.tube(upperBill, {.016f * hk, .013f * hk, .008f * hk, .0025f * hk}, beakP, 8);
        face.cone(M4::trs(hc + V3{0, -.016f * hk, hr.z * .98f}, Q::rx(1.68f)), .011f * hk, .024f * hk, P(rgb(0x2e2824), M_GLOSSY), 8);
        rigidParts[2].append(face, M4{});
        break;
    }
    case Beast::Lamb: {
        // Photorealistic winter-fleeced hill sheep (Ovis aries, Suffolk/Blackface type):
        // dense crimped wool barrel & breeches (M_SHEEPWOOL), convex Roman dark nasal profile & tapered muzzle
        // (M_HORSECOAT), woolly poll topknot, articulated cupped leaf ears (bone 15), amber eyes with horizontal
        // rectangular pupils, slender dark cannon bones, cloven black hooves with dewclaws, and woolly tail (bone 16).
        m.cell = .0055f; m.weightSharpness = 1.f / .018f;
        const V3 woolIvory = rgb(0xf4efe3), woolWarm = rgb(0xe4d9c5);
        const V3 faceDark = rgb(0x26211e), muzzleDust = rgb(0x3a3430), innerEar = rgb(0x6e5e56);
        const Paint woolP = P(woolIvory, M_SHEEPWOOL);
        const Paint faceP = P(faceDark, M_HORSECOAT);
        const Paint muzzP = P(muzzleDust, M_HORSECOAT);
        const Paint hoofP = P(rgb(0x141210), M_GLOSSY);

        // Deep, plump winter-fleeced barrel torso (bone 0, smooth shoulder blend to bone 1).
        V3 bodyC = j[0] + V3{0, .042f, -.005f};
        auto& core = m.capsule(bodyC + V3{0, .005f, -.195f}, bodyC + V3{0, .005f, .190f}, .148f, .155f, 0, woolP, .048f, 1);
        core.noiseAmp = .013f;
        auto& ribs = m.ellipsoid(bodyC + V3{0, -.005f, -.010f}, {.184f, .162f, .248f}, 0, woolP, .052f);
        ribs.noiseAmp = .015f;
        auto& brisket = m.ellipsoid(j[0] + V3{0, .018f, .212f}, {.142f, .132f, .112f}, 0, woolP, .044f);
        brisket.noiseAmp = .012f;
        auto& rump = m.ellipsoid(j[0] + V3{0, .052f, -.215f}, {.158f, .142f, .122f}, 0, woolP, .044f);
        rump.noiseAmp = .013f;
        auto& withers = m.ellipsoid(j[1] + V3{0, .022f, -.045f}, {.122f, .098f, .105f}, 0, woolP, .042f);
        withers.noiseAmp = .010f;

        // Thick woolly neck & soft throat fleece (bone 1 -> bone 2).
        auto& neck = m.capsule(j[1] + V3{0, -.010f, -.025f}, j[2] + V3{0, -.028f, -.026f}, .102f, .072f, 1, woolP, .036f, 2);
        neck.noiseAmp = .011f;
        auto& throat = m.ellipsoid(mix(j[1], j[2], .42f) + V3{0, -.042f, .018f}, {.074f, .062f, .078f}, 1, woolP, .032f);
        throat.noiseAmp = .009f;

        // Articulated plump woolly hanging tail on bone 16.
        V3 tRoot = j[16];
        auto& tail = m.capsule(tRoot, tRoot + V3{0, -.155f, -.042f}, .042f, .028f, 16, woolP, .024f);
        tail.noiseAmp = .008f;

        // Anatomical Suffolk/Blackface sheep head (bone 2): cranium, brow ridges, convex Roman nose, jaw & muzzle.
        V3 hc = j[2];
        m.ellipsoid(hc + V3{0, -.002f, .008f}, {.054f, .054f, .064f}, 2, faceP, .020f).priority = .006f;
        // Plush woolly poll topknot & jowl cheek fringe.
        auto& poll = m.ellipsoid(hc + V3{0, .044f, -.016f}, {.064f, .044f, .058f}, 2, woolP, .022f);
        poll.noiseAmp = .009f; poll.priority = .008f;
        for (int sd = -1; sd <= 1; sd += 2) {
            auto& jowl = m.ellipsoid(hc + V3{sd * .048f, -.018f, -.028f}, {.034f, .038f, .038f}, 2, woolP, .018f);
            jowl.noiseAmp = .007f;
            // Subtle bony brow arch framing each lateral eye.
            m.ellipsoid(hc + V3{sd * .044f, .020f, .032f}, {.018f, .012f, .024f}, 2, faceP, .010f).priority = .008f;
        }
        // Gently convex ("Roman") nasal bridge sloping down to tapered velvety muzzle.
        V3 noseMid = hc + V3{0, -.016f, .076f};
        V3 noseTip = hc + V3{0, -.052f, .134f};
        m.capsule(hc + V3{0, .006f, .025f}, noseMid, .044f, .034f, 2, faceP, .016f).priority = .008f;
        m.capsule(noseMid, noseTip, .033f, .025f, 2, muzzP, .014f).priority = .009f;
        // Tapered lower jaw & soft chin.
        m.capsule(hc + V3{0, -.036f, .024f}, noseTip + V3{0, -.016f, -.012f}, .034f, .020f, 2, faceP, .014f).priority = .007f;
        // Sculpted dark nostril pads & central ovine philtrum cleft at muzzle tip.
        for (int sd = -1; sd <= 1; sd += 2) {
            m.ellipsoid(noseTip + V3{sd * .014f, .004f, .014f}, {.007f, .006f, .008f}, 2, P(rgb(0x161312), M_SKIN), .004f).priority = .012f;
        }
        m.ellipsoid(noseTip + V3{0, -.005f, .020f}, {.016f, .011f, .010f}, 2, P(rgb(0x201b19), M_SKIN), .005f).priority = .011f;

        // Articulated broad cupped leaf-shaped ovine ears on bone 15 (relative to head pivot j[15] = j[2]).
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 e0 = hc + V3{sd * .046f, .022f, -.014f};
            V3 e1 = hc + V3{sd * .108f, .012f, .004f};
            V3 e2 = hc + V3{sd * .148f, -.008f, .022f};
            m.capsule(e0, e1, .020f, .024f, 15, faceP, .009f).priority = .010f;
            m.capsule(e1, e2, .023f, .010f, 15, faceP, .008f).priority = .010f;
            auto& ein = m.capsule(e0 + V3{0, -.005f, .011f}, mix(e1, e2, .65f) + V3{0, -.004f, .010f}, .013f, .009f, 15, P(innerEar, M_HORSECOAT), .006f);
            ein.paintOnly = true; ein.priority = .012f;
        }

        // Four legs: woolly upper-leg breeches transitioning cleanly into slender dark cannon bones, fetlocks & cloven hooves!
        for (int k = 0; k < 4; k++) {
            int a = 3 + k * 3;
            bool hind = (j[a].z < 0.f);
            // Thick wool fleece draping down upper leg (shoulder/thigh breeches) onto upper bone.
            V3 breechEnd = mix(j[a], j[a + 1], hind ? .58f : .48f);
            auto& br = m.capsule(j[a] + V3{0, .035f, 0}, breechEnd, hind ? .078f : .068f, .042f, a, woolP, .036f, a + 1);
            br.noiseAmp = .008f;
            // Lower thigh / forearm in sleek dark hair down to knee (carpus) / hock (tarsus).
            m.capsule(mix(j[a], j[a + 1], .38f), j[a + 1], .034f, .023f, a, faceP, .016f, a + 1).priority = .005f;
            // Subtle knee/hock joint bulb.
            m.ellipsoid(j[a + 1], {.024f, .026f, .026f}, a + 1, faceP, .010f).priority = .006f;
            // Slender dark cannon bone down to fetlock.
            m.capsule(j[a + 1], j[a + 2] + V3{0, .012f, 0}, .021f, .017f, a + 1, faceP, .010f, a + 2).priority = .006f;
            // Fetlock bulb & angled pastern.
            m.ellipsoid(j[a + 2] + V3{0, .004f, .002f}, {.019f, .018f, .021f}, a + 2, faceP, .008f).priority = .007f;
            // Broad cleft / cloven dark glossy hooves resting cleanly at y = 0 (j[a+2].y = 0.050 -> bottom at 0.000).
            V3 toeBase = j[a + 2] + V3{0, -.034f, .013f};
            for (int cl = -1; cl <= 1; cl += 2) {
                m.capsule(j[a + 2] + V3{cl * .009f, -.008f, .005f}, toeBase + V3{cl * .010f, -.001f, .009f},
                          .012f, .013f, a + 2, hoofP, .005f).priority = .010f;
            }
            // Small rear dewclaws above the heel.
            for (int cl = -1; cl <= 1; cl += 2) {
                m.ellipsoid(j[a + 2] + V3{cl * .011f, -.005f, -.016f}, {.005f, .007f, .007f}, a + 2, hoofP, .003f).priority = .010f;
            }
        }

        // Organic winter wool shading variation via SDF painter (warm lanolin underbelly/crevices, sun-bleached back,
        // subtle dusty muzzle sheen).
        m.painter = [=, bodyC = bodyC, noseTip = noseTip](V3 p, V3 n, const Paint& base) -> Paint {
            Paint out = base;
            if (base.mat == M_SHEEPWOOL) {
                float belly = smoothstep(bodyC.y - .04f, bodyC.y - .16f, p.y);
                float patch = .5f + .5f * std::sin(p.x * 19.f + p.z * 14.f) * std::cos(p.y * 17.f - p.z * 11.f);
                V3 col = mix(woolIvory, woolWarm, belly * .65f + (1.f - std::max(0.f, n.y)) * .22f);
                out.color = col * (.93f + .11f * patch);
            } else if (base.mat == M_HORSECOAT) {
                float muzzD = length(p - noseTip);
                if (muzzD < .055f) out.color = mix(muzzleDust, faceDark, muzzD / .055f);
            }
            return out;
        };

        // Lifelike wide-set lateral ovine eyes: golden-amber iris + iconic horizontal rectangular dark pupil + catchlight!
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 ec = hc + V3{sd * .045f, .006f, .039f};
            V3 outDir = normalize(V3{sd * .78f, .06f, .62f});
            Q eyeQ = fromTo({0, 0, 1}, outDir);
            float r = .0115f;
            // Golden-amber ovine iris globe.
            eyes.sphere(M4::trs(ec, eyeQ, {r * 1.08f, r * .92f, r * .72f}), P(rgb(0xc89a44), M_EYE), 12, 8);
            // Iconic horizontal rectangular ovine pupil!
            eyes.roundBox(M4::trs(ec + outDir * (r * .56f), eyeQ), {r * .58f, r * .22f, r * .22f}, r * .10f, P(rgb(0x0b0908), M_EYE), 2);
            // Tiny crisp sky catchlight.
            eyes.sphere(M4::trs(ec + outDir * (r * .74f) + V3{0, r * .28f, .002f}, {}, V3{1, 1, 1} * (r * .20f)), P({3, 3, 3}, M_LAMP), 6, 4);
        }
        rigidParts[2].append(eyes, M4{});
        break;
    }
    default: break;
    }
    MeshData mesh = polygonize(m);
    for (int b = 0; b < kBones; b++) if (!rigidParts[b].v.empty()) appendRigid(mesh, rigidParts[b], b);
    mesh.computeBounds();
    return {std::move(mesh), j, 1.f};
}

} // namespace wp
