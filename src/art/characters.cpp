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
// microchip on the chest with gold pins and teal circuit traces, cream/teal
// fair-isle bands at the hem, cuffs and collar. Painted in bind space.
const V3 kPlum = rgb(0x6a1f4e), kGold = rgb(0xf3bf45), kTeal = rgb(0x45cfc6), kCream = rgb(0xf4e8cf), kInk = rgb(0x123a4a);

float starburst(float u, float v, float R, int rays) {
    float r = std::sqrt(u * u + v * v) / R; if (r > 1.05f) return 0;
    float a = std::atan2(v, u);
    float spike = std::pow(std::fabs(std::cos(a * rays * .5f)), 6.f);
    float edge = .28f + .72f * spike;
    float core = r < .26f ? 1.f : 0.f;
    return (r < edge || core > 0) ? 1.f : 0.f;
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
        // Chest microchip with pins and circuit traces.
        V3 chip{0, mix(j[CHEST].y, shoulderY, .48f), j[CHEST].z + .1f * hs};
        if (stamp(chip, {0, 0, 1}, u, v)) {
            float h = .052f * hs, au = std::fabs(u), av = std::fabs(v);
            float box = std::max(au, av);
            if (box < h * .42f) { put(kGold); return out; }
            if (box < h * .86f) { put(kInk); if (std::fabs(au - av) < h * .07f && box > h * .5f) put(kTeal); return out; }
            if (box < h) { put(kCream); return out; }
            // Pins: four per side.
            float along = au > av ? av : au, across = std::max(au, av);
            if (across < h * 1.32f && std::fabs(fract(along / (h * .5f) + .5f) - .5f) < .17f && along < h * .9f) { put(kGold); return out; }
            // Traces: horizontal from the chip, then 45 degrees, ending in nodes.
            for (int k = -1; k <= 1; k++) {
                float y0 = k * h * .55f, x0 = h * 1.3f, x1 = h * (2.4f + .5f * std::fabs(float(k))), x2 = x1 + h * .9f;
                float y2 = y0 + (k == 0 ? 0.f : k * h * .9f);
                auto seg = [&](float ax_, float ay, float bx, float by) {
                    float px = au - ax_, py = v - ay, dx = bx - ax_, dy = by - ay;
                    float t = clamp((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1);
                    float ex = px - dx * t, ey = py - dy * t; return std::sqrt(ex * ex + ey * ey);
                };
                float d = std::min(seg(x0, y0, x1, y0), seg(x1, y0, x2, y2));
                if (d < h * .1f) { put(kTeal); return out; }
                float nd = std::sqrt((au - x2) * (au - x2) + (v - y2) * (v - y2));
                if (nd < h * .24f) { put(nd < h * .13f ? kGold : kCream); return out; }
            }
        }
        // Gold starbursts (Claude-style sparkles) on shoulders, sleeves, sides and back.
        struct Burst { V3 c; V3 f; float r; int rays; };
        const Burst bursts[] = {
            {{shoulderX * .62f, shoulderY - .07f * hs, j[CHEST].z + .09f * hs}, normalize({.3f, .2f, 1}), .042f * hs, 10},
            {{-shoulderX * .62f, shoulderY - .07f * hs, j[CHEST].z + .09f * hs}, normalize({-.3f, .2f, 1}), .042f * hs, 10},
            {{shoulderX * .55f, pelvisY + .1f * hs, j[PELVIS].z + .12f * hs}, normalize({.25f, 0, 1}), .036f * hs, 8},
            {{-shoulderX * .55f, pelvisY + .1f * hs, j[PELVIS].z + .12f * hs}, normalize({-.25f, 0, 1}), .036f * hs, 8},
            {{0, mix(j[CHEST].y, shoulderY, .4f), j[CHEST].z - .11f * hs}, {0, 0, -1}, .07f * hs, 12},
            {{0, pelvisY + .08f * hs, j[PELVIS].z - .12f * hs}, {0, 0, -1}, .045f * hs, 8},
        };
        for (auto& b : bursts) if (stamp(b.c, b.f, u, v) && starburst(u, v, b.r, b.rays) > 0) { put(kGold); return out; }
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
    if (o.hairStyle == HairStyle::Bob) {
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
    V3 chestC{0, mix(j[CHEST].y, j[LSHOULDER].y, .52f), j[CHEST].z - .005f * hs};
    V3 chestR{shoulderW * .9f * g, (j[LSHOULDER].y - j[CHEST].y) * .78f + .035f * hs, .118f * hs * g};
    if (female) chestR.z *= 1.04f;
    if (K.story) { chestR.x *= 1.04f; chestR.z *= 1.06f; }
    if (body == Body::AdultM && o.beard) { chestR.z *= 1.25f; chestR.x *= 1.08f; } // Santa's round belly
    m.ellipsoid(chestC, chestR, CHEST, coat, .05f * hs * bl).noiseAmp = K.clay;
    float bellyR = (o.beard ? .19f : .145f) * hs * g;
    auto& ab = m.capsule(j[PELVIS] + V3{0, .06f * hs, .01f * hs}, j[CHEST] + V3{0, .02f * hs, 0}, bellyR, bellyR * .96f, PELVIS, coat, .06f * hs * bl, CHEST);
    ab.noiseAmp = K.clay;
    if (o.beard) m.ellipsoid(j[PELVIS] + V3{0, .16f * hs, .06f * hs}, V3{.21f, .2f, .2f} * hs, PELVIS, coat, .08f * hs);
    float hipW = std::fabs(j[LHIP].x) + .062f * hs;
    m.ellipsoid(j[PELVIS] + V3{0, -.01f * hs, .025f * hs}, V3{hipW * g * (female ? 1.06f : 1), .105f * hs, .118f * hs * g}, PELVIS,
                o.coatLong || o.lower == Lower::Robe || o.lower == Lower::Dress ? coat : (o.sweater ? trousers : coat), .05f * hs * bl);
    // Shoulder caps.
    for (int s = 0; s < 2; s++) m.ellipsoid(j[s ? RSHOULDER : LSHOULDER] + V3{0, -.005f * hs, -.005f * hs}, V3{.062f, .06f, .062f} * hs * g, s ? RSHOULDER : LSHOULDER, coat, .045f * hs * bl);
    // Coat skirt / robe / dress (skinned to the pelvis only).
    if (o.coatLong || o.lower == Lower::Robe || o.lower == Lower::Dress || o.lower == Lower::Skirt) {
        bool full = o.lower == Lower::Robe || o.lower == Lower::Dress;
        // Santa's coat (coatLong) ends at mid-thigh, so the knees show in profile: the skirt is rigid to the pelvis and a
        // hem at the knee hid them, which read as a crouch.
        float bottom = full ? j[LANKLE].y + .07f * hs : (o.lower == Lower::Skirt ? mix(j[LKNEE].y, j[LHIP].y, .12f) : mix(j[LKNEE].y, j[LHIP].y, o.coatLong ? .45f : .25f));
        float rTop = hipW * .98f, rBot = full ? .27f * hs : .22f * hs;
        Paint pp = (o.lower == Lower::Skirt && !o.coatLong) ? trousers : coat;
        if (o.lower == Lower::Dress || o.lower == Lower::Robe) pp = coat;
        auto& sk = m.capsule({0, j[PELVIS].y + .02f * hs, j[PELVIS].z + .02f * hs}, {0, bottom, j[PELVIS].z + .03f * hs}, rTop * g, rBot * g, PELVIS, pp, .05f * hs);
        sk.exclusive = true; sk.noiseAmp = K.clay;
        if (o.coatLong && o.coatTrim.x > 0) {  // fur hem (Santa)
            auto& hem = m.torus({0, bottom + .015f * hs, j[PELVIS].z + .03f * hs}, rBot * g * .98f, .028f * hs, PELVIS, P(o.coatTrim, M_COTTON), .01f * hs);
            hem.exclusive = true; hem.priority = .004f;
        }
    }
    // Neck.
    m.capsule({0, j[LSHOULDER].y - .03f * hs, j[CHEST].z}, j[HEAD] + V3{0, .015f * hs, -.005f * hs}, .056f * hs, .05f * hs, CHEST, skin, .03f * hs * bl, HEAD);

    // ---------------------------------------------------------------- head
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
        auto& hcap = m.ellipsoid(hc + V3{0, hr.y * .14f, -hr.z * .12f}, V3{hr.x * 1.05f, hr.y * .97f, hr.z * 1.0f}, HEAD, hairP, .01f * hs);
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
    // Beard (Santa).
    if (o.beard) {
        auto& bd = m.ellipsoid(hc + V3{0, -hr.y * .62f, hr.z * .5f}, V3{hr.x * 1.0f, hr.y * .85f, hr.z * .62f}, HEAD, P(rgb(0xf5f3ee), M_COTTON), .02f * hs);
        bd.priority = .002f; bd.noiseAmp = .004f * hs;
        for (int s = -1; s <= 1; s += 2) m.ellipsoid(hc + V3{s * hr.x * .28f, -hr.y * .3f, hr.z * .92f}, V3{.04f, .018f, .02f} * hs, HEAD, P(rgb(0xf8f6f2), M_COTTON), .01f * hs).priority = .003f;
    }

    // ---------------------------------------------------------------- hats
    Paint hatP = P(o.hat, o.hatKind == Hat::Santa || o.hatKind == Hat::Elf ? K.cloth : M_KNIT);
    V3 crown = hc + V3{0, hr.y * .98f, -hr.z * .05f};
    switch (o.hatKind) {
    case Hat::Beanie: case Hat::Bobble: {
        auto& cap = m.ellipsoid(hc + V3{0, hr.y * .3f, -hr.z * .04f}, V3{hr.x * 1.1f, hr.y * .86f, hr.z * 1.1f}, HEAD, hatP, .01f * hs);
        cap.priority = .004f;
        auto& rim = m.torus(hc + V3{0, hr.y * .2f, -hr.z * .02f}, hr.x * 1.08f, .02f * hs * headK, HEAD, P(o.hatTrim, M_KNIT), .008f * hs, Q::rx(-.18f));
        rim.priority = .005f;
        if (o.hatKind == Hat::Bobble) m.ellipsoid(crown + V3{0, .03f * hs, 0}, V3{.036f, .034f, .036f} * hs * headK, HEAD, P(o.pompom, M_COTTON), .01f * hs).noiseAmp = .003f * hs;
        break;
    }
    case Hat::Santa: case Hat::Elf: {
        bool santa = o.hatKind == Hat::Santa;
        m.ellipsoid(hc + V3{0, hr.y * .35f, -hr.z * .02f}, V3{hr.x * 1.08f, hr.y * .72f, hr.z * 1.08f}, HEAD, hatP, .01f * hs).priority = .004f;
        V3 base = hc + V3{0, hr.y * .7f, -hr.z * .05f};
        V3 tip = santa ? hc + V3{hr.x * .25f, hr.y * 1.55f, -hr.z * 1.45f} : hc + V3{0, hr.y * 2.3f, -hr.z * .6f};
        m.capsule(base, mix(base, tip, .55f) + V3{0, santa ? .02f * hs : .03f * hs, 0}, hr.x * .95f, hr.x * .45f, HEAD, hatP, .02f * hs);
        m.capsule(mix(base, tip, .55f) + V3{0, santa ? .02f * hs : .03f * hs, 0}, tip, hr.x * .45f, .012f * hs, HEAD, hatP, .015f * hs);
        auto& brim = m.torus(hc + V3{0, hr.y * .33f, -hr.z * .02f}, hr.x * 1.07f, (santa ? .03f : .022f) * hs * headK, HEAD, P(o.hatTrim, santa ? M_COTTON : M_KNIT), .006f * hs, Q::rx(-.15f));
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
        auto& t1 = m.ellipsoid(hc + V3{0, hr.y * .55f, -hr.z * .05f}, V3{hr.x * 1.25f, hr.y * .7f, hr.z * 1.2f}, HEAD, P(o.hat, K.cloth), .02f * hs);
        t1.priority = .004f; t1.noiseAmp = .003f * hs;
        break;
    }
    default: break;
    }

    // ---------------------------------------------------------------- arms
    for (int s = 0; s < 2; s++) {
        int sh = s ? RSHOULDER : LSHOULDER, el = s ? RELBOW : LELBOW, wr = s ? RWRIST : LWRIST;
        m.capsule(j[sh], j[el], .054f * hs * g, .046f * hs * g, sh, coat, .03f * hs * bl, el).noiseAmp = K.clay;
        m.capsule(j[el], j[wr], .046f * hs * g, .041f * hs * g, el, coat, .025f * hs * bl, wr).noiseAmp = K.clay;
        // Cuff.
        V3 dir = normalize(j[wr] - j[el]);
        if (o.coatTrim.x > 0 && o.hatKind == Hat::Santa) m.torus(j[wr] - dir * .02f * hs, .047f * hs, .016f * hs, el, P(o.coatTrim, M_COTTON), .005f * hs, fromTo({0, 1, 0}, dir)).priority = .004f;
        // Mitten / hand.
        float hk = K.hand * hs * o.handSize;
        V3 hcen = j[wr] + dir * (.05f * hk);
        auto& hand = m.ellipsoid(hcen, V3{.036f, .056f, .028f} * hk, wr, mitt, .018f * hs, fromTo({0, 1, 0}, dir) * Q::ry(s ? -.3f : .3f));
        hand.priority = .002f;
        V3 thumbSide = normalize(cross(dir, V3{0, 1, 0})) * (s ? -1.f : 1.f);
        m.ellipsoid(hcen + thumbSide * (.028f * hk) - dir * (.012f * hk) + V3{0, 0, .012f * hk}, V3{.017f, .028f, .017f} * hk, wr, mitt, .012f * hs, fromTo({0, 1, 0}, normalize(dir + thumbSide))).priority = .002f;
    }

    // ---------------------------------------------------------------- legs and boots
    for (int s = 0; s < 2; s++) {
        int hp = s ? RHIP : LHIP, kn = s ? RKNEE : LKNEE, an = s ? RANKLE : LANKLE, so = s ? RSOLE : LSOLE;
        float thick = (o.lower == Lower::SnowPants ? 1.15f : o.lower == Lower::Leggings ? .9f : 1.f) * g;
        Paint legP = trousers;
        m.capsule(j[hp] + V3{0, .02f * hs, 0}, j[kn], .084f * hs * thick, .062f * hs * thick, hp, legP, .04f * hs * bl, kn).noiseAmp = K.clay;
        m.capsule(j[kn], j[an] + V3{0, .03f * hs, 0}, .06f * hs * thick, .046f * hs * thick, kn, legP, .03f * hs * bl, an).noiseAmp = K.clay;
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

    if (o.aiSweater) m.painter = aiSweaterPainter(j, hs);
    MeshData mesh = polygonize(m);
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
    // Hat bobble (cone hats) and star clip.
    if (o.hatKind == Hat::Santa || o.hatKind == Hat::Elf) {
        bool santa = o.hatKind == Hat::Santa;
        V3 tip = santa ? hc + V3{hr.x * .25f, hr.y * 1.55f, -hr.z * 1.45f} : hc + V3{0, hr.y * 2.3f, -hr.z * .6f};
        MeshData bob; bob.sphere(M4::trs(tip, {}, V3{1, 1, 1} * (.036f * hs * headK)), P(santa ? o.pompom : rgb(0xd9b13b), santa ? M_COTTON : M_GOLD), 12, 8);
        appendRigid(mesh, bob, HEAD);
    }
    if (o.starClip) {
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
    // Coat buttons.
    if (o.coatButtons && !o.sweater) {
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

Outfit claudiaOutfit() {
    Outfit o;
    o.skin = rgb(0xf2d6c6); o.hair = rgb(0x1b1a22); o.eyes = rgb(0x7b91a6);
    o.hairStyle = HairStyle::Bob; o.hairStreak = true; o.streak = rgb(0xD97757); o.starClip = true;
    o.hatKind = Hat::None; o.scarfOn = false; o.mittensOn = false; o.coatButtons = false;
    o.sweater = true; o.aiSweater = true; o.coat = kPlum;
    o.lower = Lower::Leggings; o.trousers = rgb(0x141416); o.boots = rgb(0x1b1919);
    o.freckles = true; o.angular = true; o.cellScale = .62f; o.handSize = .78f; o.seed = 7;
    return o;
}

ModelMesh buildClaudia(Style style, int garment, const Bind* bindIn) {
    if (garment == 0) return buildHuman(Body::Woman, claudiaOutfit(), style, bindIn);
    StyleK K = styleK(style);
    Bind j = bindIn ? *bindIn : humanBind(Body::Woman);
    const float hs = (j[HEAD].y - j[LSOLE].y) / 1.54f;
    SdfModel m; m.cell = .0075f; m.weightSharpness = 1.f / (.016f * hs);
    Paint black = P(rgb(0x131315), K.cloth);
    float hipW = std::fabs(j[LHIP].x) + .062f * hs;
    if (garment == 1) {  // black skirt over the leggings
        auto& sk = m.capsule({0, j[PELVIS].y + .03f * hs, j[PELVIS].z + .02f * hs}, {0, mix(j[LKNEE].y, j[LHIP].y, .5f), j[PELVIS].z + .03f * hs}, hipW * 1.06f, .175f * hs, PELVIS, black, .03f * hs);
        sk.exclusive = true; sk.noiseAmp = K.clay;
    } else {  // black snow pants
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
        // Sweater (cubs): knit over torso, with stripes.
        if (L.sweater) {
            auto& sw = m.capsule({0, hip.y + .03f, hip.z + .14f}, {0, sho.y + .04f, sho.z + .03f}, (cub ? .275f : .33f), (cub ? .27f : .33f), 0, P(L.sweaterColor, M_KNIT), .04f, 1);
            sw.priority = .01f; sw.noiseAmp = .002f;
            for (int k = 0; k < 3; k++) {
                float z = mix(hip.z + .1f, sho.z, (k + .5f) / 3.f);
                auto& st = m.box({0, (hip.y + sho.y) * .5f, z}, V3{.4f, .4f, .025f}, .005f, 0, P(L.sweater2, M_KNIT), 0);
                st.paintOnly = true; st.priority = .012f;
            }
            for (int k = 0; k < 2; k++) {  // sleeves on the fore limbs
                int a = 3 + k * 3;
                auto& sl = m.capsule(j[a] + V3{0, .06f, 0}, mix(j[a], j[a + 1], .7f), .135f * s, .105f * s, a, P(L.sweaterColor, M_KNIT), .03f, a + 1);
                sl.priority = .01f;
            }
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
        bool calf = kind == Beast::Calf; float s = calf ? .83f : 1.f;
        m.cell = .011f * s;
        V3 hip = (j[9] + j[12]) * .5f, sho = (j[3] + j[6]) * .5f;
        V3 brown = L.coat;
        m.capsule({0, hip.y + .03f * s, hip.z - .05f * s}, {0, sho.y - .02f * s, sho.z + .02f * s}, .2f * s, .21f * s, 0, fur(brown), .06f * bl, 1).noiseAmp = K.clay;
        m.ellipsoid({0, hip.y, hip.z - .02f * s}, V3{.17f, .21f, .22f} * s, 0, fur(brown), .06f * bl);
        m.ellipsoid({0, sho.y, sho.z + .03f * s}, V3{.16f, .23f, .2f} * s, 1, fur(brown), .06f * bl);
        auto& rump = m.ellipsoid({0, hip.y + .02f * s, hip.z - .2f * s}, V3{.16f, .17f, .08f} * s, 0, fur(rgb(0xf0e8da)), 0);
        rump.paintOnly = true; rump.priority = .01f;
        auto& bellyP = m.ellipsoid({0, (hip.y + sho.y) * .5f - .2f * s, (hip.z + sho.z) * .5f}, V3{.18f, .08f, .45f} * s, 0, fur(tone(brown, 1.5f)), 0);
        bellyP.paintOnly = true;
        // Neck with a pale mane.
        m.capsule(j[1] + V3{0, .05f, .02f} * s, j[2] + V3{0, -.06f, -.02f} * s, .13f * s, .085f * s, 1, fur(brown), .05f * bl, 2);
        auto& mane = m.capsule(j[1] + V3{0, -.05f, .12f} * s, mix(j[1], j[2], .7f) + V3{0, -.07f, .06f} * s, .1f * s, .07f * s, 1, fur(rgb(0xe9dfcc)), .03f, 2);
        mane.priority = .004f; mane.noiseAmp = .006f * s;
        // Head: skull + long muzzle down to the nose site.
        V3 hc = j[2] + V3{0, .0f, .02f} * s, nose = length(j[17]) > .01f ? j[17] : j[2] + V3{0, -.138f, .417f} * (calf ? .91f : 1.f);
        float hk = K.story ? 1.15f : 1.f;
        m.ellipsoid(hc, V3{.075f, .085f, .1f} * s * hk, 2, fur(brown), .03f * bl);
        m.capsule(hc + V3{0, -.01f, .04f} * s, nose, .065f * s * hk, .042f * s * hk, 2, fur(tone(brown, 1.15f)), .03f * bl);
        m.ellipsoid(nose + V3{0, .0f, .005f} * s, V3{.03f, .025f, .022f} * s * hk, 2, P(L.redNose ? rgb(0xd0101a) : rgb(0x24201e), L.redNose ? M_GLOSSY : M_SKIN), .008f).priority = .01f;
        for (int sd = -1; sd <= 1; sd += 2) {  // ears
            V3 e0 = hc + V3{sd * .06f, .06f, -.03f} * s, e1 = e0 + V3{sd * .1f, .04f, -.03f} * s;
            m.capsule(e0, e1, .025f * s, .012f * s, 2, fur(brown), .01f);
        }
        for (int k = 0; k < 4; k++) {
            int a = 3 + k * 3; bool hind = k >= 2;
            m.capsule(j[a] + V3{0, .04f, 0} * s, j[a + 1], (hind ? .095f : .075f) * s, .042f * s, a, fur(brown), .05f * bl, a + 1);
            m.capsule(j[a + 1], j[a + 2] + V3{0, .03f, 0} * s, .038f * s, .028f * s, a + 1, fur(tone(brown, .85f)), .02f, a + 2);
            auto& hoof = m.capsule(j[a + 2] + V3{0, .03f, 0} * s, j[a + 2] + V3{0, -.07f, .02f} * s, .032f * s, .038f * s, a + 2, P(rgb(0x2a2420), M_GLOSSY), .01f);
            hoof.priority = .004f;
        }
        m.capsule(j[16], j[16] + V3{0, .05f, -.08f} * s, .04f * s, .02f * s, 16, fur(rgb(0xf3ece0)), .02f);
        if (L.harness) {
            auto& col = m.torus(mix(j[1], j[2], .25f), .14f * s, .025f, 1, P(rgb(0xb3121b), M_LEATHER), .01f, Q::rx(1.1f));
            col.priority = .02f;
            auto& band = m.torus({0, sho.y + .02f, sho.z - .12f * s}, .21f * s, .022f, 1, P(rgb(0xb3121b), M_LEATHER), .01f, Q::rx(PI * .5f));
            band.priority = .02f;
            for (int k = -2; k <= 2; k++) {
                float a = k * .35f; V3 c = mix(j[1], j[2], .25f) + V3{std::sin(a) * .15f * s, -std::cos(a) * .12f * s + .0f, .05f * s};
                rigidParts[1].sphere(M4::trs(c, {}, V3{.022f, .022f, .022f} * s), P(rgb(0xe8c04a), M_GOLD), 8, 6);
            }
        }
        if (L.antlers && !calf) {
            // Branching antlers (rigid on the head bone).
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 b0 = hc + V3{sd * .04f, .07f, -.02f} * s;
                V3 b1 = b0 + V3{sd * .1f, .14f, -.05f} * s, b2 = b1 + V3{sd * .06f, .16f, .02f} * s, b3 = b2 + V3{sd * -.01f, .13f, .07f} * s;
                rigidParts[2].tube({b0, b1, b2, b3}, {.016f * s, .013f * s, .010f * s, .006f * s}, P(rgb(0xcbb79a), M_ANTLER), 6);
                for (int t = 0; t < 3; t++) {
                    V3 a0 = mix(b1, b3, t / 2.5f); V3 tip = a0 + V3{sd * .03f, .08f, .06f + .02f * t} * s;
                    rigidParts[2].tube({a0, mix(a0, tip, .5f) + V3{0, .01f, 0}, tip}, {.009f * s, .007f * s, .004f * s}, P(rgb(0xd3c1a5), M_ANTLER), 5);
                }
            }
        }
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .062f, .015f, .045f} * s; float r = (K.story ? .018f : .014f) * s;
            eyes.sphere(M4::trs(c, {}, {r * .7f, r, r}), P(rgb(0x120d0b), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{sd * r * .6f, r * .4f, r * .5f}, {}, V3{1, 1, 1} * (r * .22f)), P({3, 3, 3}, M_LAMP), 6, 4);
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
        for (int k = 0; k < 2; k++) {
            int a = 3 + k * 3;
            m.capsule(j[a] + V3{0, .05f, 0}, j[a + 1], .15f, .12f, a, f, .06f, a + 1).noiseAmp = .01f;
            m.capsule(j[a + 1], j[a + 2] + V3{0, .05f, 0}, .12f, .1f, a + 1, f, .04f, a + 2).noiseAmp = .008f;
            m.ellipsoid(j[a + 2] + V3{0, -.07f, .1f}, V3{.11f, .07f, .2f}, a + 2, P(rgb(0x9fb2c4), M_SKIN), .04f).priority = .004f;
            int b = 9 + k * 3;
            m.capsule(j[b], j[b + 1], .12f, .1f, b, f, .05f, b + 1).noiseAmp = .01f;
            m.capsule(j[b + 1], j[b + 2], .1f, .08f, b + 1, f, .04f, b + 2).noiseAmp = .008f;
            m.ellipsoid(j[b + 2] + V3{0, -.07f, .02f}, V3{.07f, .1f, .05f}, b + 2, P(rgb(0x9fb2c4), M_SKIN), .03f).priority = .004f;
        }
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .04f, .0f, .16f}; float r = K.story ? .02f : .015f;
            eyes.sphere(M4::trs(c, {}, {r, r, r * .7f}), P(rgb(0x0e0b0c), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{-.3f * r, .3f * r, .6f * r}, {}, V3{1, 1, 1} * (r * .25f)), P({3, 3, 3}, M_LAMP), 6, 4);
        }
        rigidParts[2].append(eyes, M4{});
        break;
    }
    case Beast::Owl: {
        m.cell = .006f; m.weightSharpness = 1.f / .012f;
        Paint w = P(rgb(0xf4f2ec), M_FEATHER);
        m.ellipsoid({0, -.01f, .02f}, {.11f, .15f, .12f}, 0, w, .04f * bl);
        m.ellipsoid(j[2] + V3{0, .01f, -.02f}, V3{.085f, .08f, .08f} * (K.story ? 1.15f : 1.f), 2, w, .04f * bl);
        m.ellipsoid({0, -.04f, -.16f}, {.06f, .015f, .09f}, 16, w, .02f);
        for (int k = 0; k < 2; k++) {
            int a = 3 + k * 3;
            auto& up = m.capsule(j[a], j[a + 1], .045f, .035f, a, w, .03f, a + 1);
            up.noiseAmp = .002f;
            m.capsule(j[a + 1], j[a + 2] + (j[a + 2] - j[a + 1]) * .3f, .035f, .012f, a + 1, w, .02f, a + 2);
            // Flight feathers: flattened slabs behind the wing bones.
            V3 dir = normalize(j[a + 2] - j[a]);
            auto& vane = m.box(mix(j[a], j[a + 2], .55f) + V3{0, -.005f, -.06f}, {.27f, .008f, .07f}, .006f, a + 1, w, .02f, fromTo({1, 0, 0}, dir * (k ? -1.f : 1.f)));
            vane.bone2 = -1;
            // Dark bars.
            for (int b = 0; b < 4; b++) {
                auto& bar = m.box(mix(j[a], j[a + 2], .3f + b * .2f) + V3{0, 0, -.06f}, {.012f, .04f, .08f}, .004f, a + 1, P(rgb(0x4a4440), M_FEATHER), 0);
                bar.paintOnly = true; bar.priority = .01f;
            }
        }
        for (int b = 0; b < 6; b++) {
            auto& sp = m.ellipsoid({(b % 3 - 1) * .05f, .05f - (b / 3) * .07f, -.1f}, {.012f, .008f, .02f}, 0, P(rgb(0x55504a), M_FEATHER), 0);
            sp.paintOnly = true; sp.priority = .01f;
        }
        MeshData eyes; V3 hc = j[2] + V3{0, .01f, -.02f};
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 c = hc + V3{sd * .032f, .01f, .07f}; float r = .015f;
            eyes.sphere(M4::trs(c, {}, {r, r, r * .6f}), P(rgb(0xf2c230), M_EYE), 10, 8);
            eyes.sphere(M4::trs(c + V3{0, 0, r * .45f}, {}, {r * .5f, r * .5f, r * .3f}), P(rgb(0x0b0b0b), M_EYE), 8, 6);
        }
        eyes.cone(M4::trs(hc + V3{0, -.01f, .075f}, Q::rx(1.9f)), .01f, .02f, P(rgb(0x2a2420), M_GLOSSY), 8);
        rigidParts[2].append(eyes, M4{});
        break;
    }
    case Beast::Lamb: {
        m.cell = .007f; m.weightSharpness = 1.f / .015f;
        Paint wool = P(rgb(0xf3eee2), M_COTTON);
        auto& b = m.ellipsoid(j[0] + V3{0, .03f, 0}, {.12f, .12f, .21f}, 0, wool, .04f);
        b.noiseAmp = .012f;
        V3 hc = j[2];
        m.capsule(j[1], j[2], .07f, .05f, 1, wool, .03f, 2).noiseAmp = .008f;
        m.ellipsoid(hc + V3{0, -.01f, .03f}, {.045f, .05f, .07f}, 2, P(rgb(0x2b2522), M_FUR), .02f).priority = .005f;
        m.ellipsoid(hc + V3{0, .03f, -.01f}, {.055f, .04f, .05f}, 2, wool, .015f).noiseAmp = .006f;
        for (int sd = -1; sd <= 1; sd += 2) m.capsule(hc + V3{sd * .04f, .02f, -.01f}, hc + V3{sd * .09f, -.01f, -.02f}, .018f, .012f, 2, P(rgb(0x2b2522), M_FUR), .01f);
        for (int k = 0; k < 4; k++) {
            int a = 3 + k * 3;
            m.capsule(j[a], j[a + 1], .03f, .02f, a, P(rgb(0x2b2522), M_FUR), .02f, a + 1);
            m.capsule(j[a + 1], j[a + 2] + V3{0, -.04f, .01f}, .02f, .017f, a + 1, P(rgb(0x2b2522), M_FUR), .01f, a + 2);
        }
        MeshData eyes;
        for (int sd = -1; sd <= 1; sd += 2) eyes.sphere(M4::trs(hc + V3{sd * .035f, .0f, .05f}, {}, V3{.008f, .008f, .008f}), P(rgb(0x0b0b0b), M_EYE), 8, 6);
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
