#include "whale.hpp"
#include "../art/whale_model.hpp"
#include "../core/random.hpp"
#include <array>

namespace wp {
namespace {
struct Path { float x0, z, dir; };
// Spine joint matrices (bone k = spine joint k, kWhaleSpine) and the joints' world positions.
struct Pose { std::array<M4, kWhaleJoints> bones; std::array<V3, kWhaleJoints> joint; };
struct Blow { float at, dur, height; int mist, drops; bool fountain; };
// First a fountain of water from the blowhole, then two misty sprays while cruising.
constexpr Blow kBlows[3] = {{2.0f, 1.6f, 5.0f, 80, 900, true}, {5.6f, .7f, 2.6f, 120, 260, true}, {8.0f, .6f, 2.0f, 100, 200, true}};
constexpr float kDiveAt = 9.0f;     // the nose reaches the top of the dive's curve
constexpr float kCruise = .7f, kDiveBoost = 1.5f;   // m/s along the track; it speeds up by kDiveBoost as it dives

// Each appearance crosses the open lead (clear of floes between z -24 and the bank at -13), centred so the
// blow, the cruise and the fluke-up all stay inside the picture, with the blow left of the low sun.
Path pathFor(int n, uint32_t seed) {
    uint32_t h = shuffleKey(seed ^ (0x5a17e3u + uint32_t(n) * 0x9e3779b9u));
    float dir = (h & 8u) ? 1.f : -1.f, middle = (dir > 0 ? 2.5f : -.5f) + (hash01(h) - .5f) * 3.f;
    return {middle - dir * 8.5f, -20.5f + (hash01(h ^ 0x77u) - .5f) * 1.4f, dir};
}

// The dive's track, d metres past the point where the nose starts down: the curve into a steep descent. The whole
// body follows it (each spine segment takes the track's pitch where it is), so the head goes under first and the
// back rolls over after it.
float trackPitch(float d) { return d <= 0 ? 0.f : -1.25f * ease((d - 1.2f) / 4.f); }
// The arch: a hump under the track around the top of the curve that rises as the dive goes on (bumpA), so the
// head passes over a low one and the tail stock over a high one, and the flukes come clear of the water.
float bumpH(float d) { return d < -1.f || d > 3.6f ? 0.f : .5f - .5f * std::cos(TAU * (d + 1.f) / 4.6f); }
float bumpSlope(float d) { return d < -1.f || d > 3.6f ? 0.f : PI / 4.6f * std::sin(TAU * (d + 1.f) / 4.6f); }
constexpr int kTrackN = 1000; constexpr float kTrackStep = .04f;
V2 track(float d) {   // (along, up) relative to the dive point
    constexpr int N = kTrackN; constexpr float step = kTrackStep;
    static const std::array<V2, N + 1> tab = [] {
        std::array<V2, kTrackN + 1> t{}; float x = 0, y = 0;
        for (int i = 1; i <= kTrackN; i++) {
            float th = trackPitch((i - .5f) * kTrackStep);
            x += std::cos(th) * kTrackStep; y += std::sin(th) * kTrackStep; t[size_t(i)] = {x, y};
        }
        return t;
    }();
    if (d <= 0) return {d, 0};
    float fi = d / step;
    if (fi >= N) { float th = trackPitch(N * step), e = d - N * step; return {tab[N].x + std::cos(th) * e, tab[N].y + std::sin(th) * e}; }
    int i = int(fi); float f = fi - float(i);
    return {mix(tab[size_t(i)].x, tab[size_t(i) + 1].x, f), mix(tab[size_t(i)].y, tab[size_t(i) + 1].y, f)};
}
// Distance the root has swum along the track by time t (cruise speed, then faster down the dive).
float travelled(float t) {
    float X = (t - kDiveAt) / 1.5f, E = X <= 0 ? 0.f : X < 1 ? X * X * X - X * X * X * X * .5f : .5f + (X - 1);
    return kCruise * t + kDiveBoost * 1.5f * E;
}

Pose pose(float t, const Path& p, float wl) {
    const float S = kWhaleScale, nose = kWhaleSpine[0];
    float rise = ease(sat(t / 2.2f));
    float dn = travelled(t) - travelled(kDiveAt);              // the nose's distance down the track
    float diving = ease(sat(dn / 2.f));
    float swim = rise * (1 - ease(sat((dn - 1.f) / 3.f)));
    // Head first while surfacing and blowing (the smile and white chin show), then level.
    float tilt = (.14f * (1 - ease(sat((t - 1.6f) / 2.2f))) + .025f) * (1 - diving);
    // Riding low: the crown of the head and the top of the back show (about 0.4 m), the rest stays under.
    float yc = wl - .8f - 2.8f * (1 - rise) + .05f * std::sin(t * 1.3f) * swim;
    float bumpA = .1f + .55f * ease((dn - 3.f) / 4.5f);
    // The flukes bend up as their base passes the arch, then follow the stock down.
    float dFluke = dn - (nose - kWhaleSpine[8]) * S;
    float flukeUp = 1.5f * smooth((dFluke + .6f) / 1.8f) * (1 - smooth((dFluke - 2.5f) / 2.f));
    std::array<float, kWhaleJoints - 1> ph{};   // pitch of each segment (nose up +)
    for (int k = 0; k < kWhaleJoints - 1; k++) {
        float zm = (kWhaleSpine[k] + kWhaleSpine[k + 1]) * .5f, d = dn - (nose - zm) * S;
        float tail = sat(-zm / .86f);   // tail strokes grow toward the flukes, lagging down the stock
        ph[size_t(k)] = trackPitch(d) + std::atan(bumpA * bumpSlope(d)) + tilt +
                        (.05f * tail + .1f * tail * tail) * std::sin(t * 2.6f + zm * 3.f) * swim;
    }
    ph[8] -= flukeUp;
    Pose o;
    const V3 fwd{p.dir, 0, 0}, up{0, 1, 0};
    auto along = [&](float a) { return fwd * std::cos(a) + up * std::sin(a); };
    float dRoot = dn - nose * S;
    V2 tr = track(dRoot);
    float diveX = travelled(kDiveAt) + nose * S;               // where the nose starts down, from the start
    o.joint[kWhaleRoot] = {p.x0 + p.dir * (diveX + tr.x), yc + tr.y + bumpA * bumpH(dRoot), p.z};
    for (int k = kWhaleRoot - 1; k >= 0; k--)
        o.joint[size_t(k)] = o.joint[size_t(k) + 1] + along(ph[size_t(k)]) * ((kWhaleSpine[k] - kWhaleSpine[k + 1]) * S);
    for (int k = kWhaleRoot + 1; k < kWhaleJoints; k++)
        o.joint[size_t(k)] = o.joint[size_t(k) - 1] - along(ph[size_t(k) - 1]) * ((kWhaleSpine[k - 1] - kWhaleSpine[k]) * S);
    float roll = .03f * std::sin(t * .9f) * (1 - diving);
    for (int k = 0; k < kWhaleJoints; k++) {
        float psi = k == 0 ? ph[0] : k == kWhaleJoints - 1 ? ph[size_t(k) - 1] : (ph[size_t(k) - 1] + ph[size_t(k)]) * .5f;
        o.bones[size_t(k)] = M4::translate(o.joint[size_t(k)]) * M4::rotate(Q::ry(p.dir * PI * .5f) * Q::rx(-psi) * Q::rz(roll)) *
                             M4::scale(V3{1, 1, 1} * S) * M4::translate({0, 0, -kWhaleSpine[k]});
    }
    return o;
}
// A model-space point on the posed whale, skinned as the mesh is.
V3 at(const Pose& p, V3 model) {
    int k; float f; whaleSkin(model.z, k, f);
    return mix(p.bones[size_t(k)].point(model), p.bones[size_t(k) + 1].point(model), f);
}
V3 rootDir(const Pose& p, V3 d) { return normalize(p.bones[kWhaleRoot].dir(d)); }
// When the flukes slip under after the fluke-up (the same for every appearance: only the start and heading differ).
float flukeEntry() {
    static const float te = [] {
        Path p{0, 0, 1}; bool up = false;
        for (float t = kDiveAt; t < 30.f; t += .02f) {
            float y = std::max(at(pose(t, p, 0), whaleFlukeEdge(0)).y, at(pose(t, p, 0), whaleFlukeEdge(1)).y);
            if (y > .1f) up = true; else if (up && y < -.05f) return t;
        }
        return kDiveAt + 5.f;
    }();
    return te;
}
float u(uint32_t h, uint32_t k) { return hash01(h + k * 0x632be5abu); }
} // namespace

WhaleCue whaleCue(double t, uint32_t seed) {
    double t0 = 7.0 + double(seed % 6);
    WhaleCue c;
    if (t < t0) return c;
    c.appearance = int(std::floor((t - t0) / kWhalePeriod));
    c.local = t - t0 - c.appearance * kWhalePeriod;
    c.visible = c.local < kWhaleShow;
    return c;
}

void addWhale(FrameDesc& f, const GpuMesh* mesh, double t, uint32_t seed, float wl, bool mini) {
    WhaleCue cue = whaleCue(t, seed);
    if (!cue.visible) return;
    const float s = float(cue.local), wind = f.wind;
    const Path path = pathFor(cue.appearance, seed);
    const uint32_t key = shuffleKey(seed * 31u + uint32_t(cue.appearance) * 7919u);
    Pose ps = pose(s, path, wl);
    V3 side = rootDir(ps, {1, 0, 0}), fwd = rootDir(ps, {0, 0, 1});
    const V3 spray = mini ? V3{1.22f, 1.22f, 1.28f} : V3{2.1f, 1.9f, 1.72f};      // back-lit mist (glows) / cotton wool
    const V3 drop = mini ? V3{1.1f, 1.1f, 1.2f} : V3{2.6f, 1.9f, 1.3f};         // sun-struck droplets / glass beads
    auto push = [&](V3 p, float size, V3 c, float a, int kind) {
        if (a <= .003f) return;
        Particle q; q.pos = p; q.size = size; q.color = c; q.alpha = std::min(a, 1.f); q.kind = kind; f.particles.push_back(q);
    };

    // The whale itself (skipped while fully under the opaque water).
    float top = -1e9f;
    for (const V3& j : ps.joint) top = std::max(top, j.y + .25f * kWhaleScale);
    top = std::max({top, at(ps, whaleFlukeEdge(0)).y, at(ps, whaleFlukeEdge(1)).y});
    if (mesh && top > wl - .05f) {
        int off = int(f.bones.size());
        for (int b = 0; b < 17; b++) f.bones.push_back(ps.bones[size_t(std::min(b, kWhaleJoints - 1))]);
        Instance inst; inst.boneOffset = off; inst.variation = .37f;
        f.add(mesh, inst);
    }

    // Blows: a V of mist from the paired blowholes that billows, drifts and settles, with droplets falling back.
    for (int b = 0; b < 3; b++) {
        const Blow& B = kBlows[b];
        if (s < B.at || s > B.at + B.dur + 5.f) continue;
        for (int i = 0; i < B.mist; i++) {
            uint32_t h = shuffleKey(key + uint32_t(b) * 977u + uint32_t(i));
            float tl = B.at + B.dur * std::pow(u(h, 0), .8f), age = s - tl, life = (b ? 2.2f : 3.4f) + 1.2f * u(h, 1);
            if (age < 0 || age > life) continue;
            Pose pl = pose(tl, path, wl);
            V3 base = at(pl, whaleBlowhole());
            V3 sd = rootDir(pl, {1, 0, 0}), fw = rootDir(pl, {0, 0, 1});
            V3 dir = normalize(V3{0, 1, 0} + sd * ((i & 1) ? .2f : -.2f) + fw * .08f);
            float reach = B.height * (.6f + .4f * u(h, 2));
            float scale = B.height / 6.5f * .8f + .2f, spread = (.12f + .85f * age) * scale;  // bursts into a bushy plume
            V3 p = base + dir * (reach * (1 - std::exp(-3.f * age))) + V3{u(h, 3) - .5f, (u(h, 4) - .5f) * .5f, u(h, 5) - .5f} * (2 * spread);
            p.x += wind * .45f * age * age;
            float settle = std::max(0.f, age - 1.2f); p.y -= .12f * settle * settle;
            float size = (.25f + .7f * age) * scale * (mini ? 1.25f : 1.f);
            // Against the bright sky the dense spray reads grey-lilac, with sun-struck puffs and sparkles.
            float glow = sat(u(h, 6) * .85f * (1 - age / life));
            V3 c = mini ? mix(V3{.8f, .8f, .86f}, spray, u(h, 6)) : mix(V3{.64f, .64f, .77f}, V3{1.6f, 1.45f, 1.3f}, glow);
            float dense = 1.f + 1.2f * (1 - sat(age / .7f));  // the column is thick near the blowhole
            float haze = b == 0 ? .55f : .9f;                   // the fountain's mist is a veil; the sprays are mostly mist
            push(p, size, c, .45f * haze * dense * smooth(age * 5) * std::pow(1 - age / life, 1.3f) * (mini ? 1.3f : 1.f), 0);
            if (i % 4 == 0 && age < 1.3f) push(p, mini ? .05f : .04f, drop, .55f * (1 - age / 1.3f), 1);
        }
        for (int i = 0; i < B.drops; i++) {
            uint32_t h = shuffleKey(key ^ (uint32_t(b) * 0x51edu + uint32_t(i) * 0x2545f491u));
            float tl = B.at + B.dur * (B.fountain ? u(h, 0) : .9f * u(h, 0)), age = s - tl;
            if (age < 0 || age > 3.2f) continue;
            Pose pl = pose(tl, path, wl);
            V3 sd = rootDir(pl, {1, 0, 0}), fw = rootDir(pl, {0, 0, 1});
            V3 base = at(pl, whaleBlowhole());
            if (B.fountain) {
                // A jet of water: mostly a tight column, with wider arcs that open into the fountain's crown.
                float theta = mix(.03f, .62f, u(h, 1) * u(h, 1) * u(h, 1)), phi = u(h, 2) * TAU;
                V3 dir = normalize(V3{0, 1, 0} * std::cos(theta) + (sd * std::cos(phi) + fw * std::sin(phi)) * std::sin(theta));
                float v0 = std::sqrt(2 * 9.8f * B.height) * (.85f + .25f * u(h, 3)) * (1 - .25f * theta);
                V3 v = dir * v0;
                float land = (v.y + std::sqrt(v.y * v.y + 19.6f * std::max(0.f, base.y - wl))) / 9.8f;
                V3 p = base + v * age; p.y -= 4.9f * age * age; p.x += wind * .2f * age * age;
                if (age > land) {  // splash where the water falls back into the sea
                    float a = age - land;
                    if (a < .5f && i % 4 == 1) {
                        V3 q = base + v * land; q.y = wl + .05f + .3f * a * (1 - a / .5f);
                        push(q, .1f + .25f * a, spray, .35f * (1 - a / .5f), 0);
                    }
                    continue;
                }
                bool lit = u(h, 5) < .4f;  // sunlit highlights over blue-grey water that reads against the sky
                V3 c = mini ? (lit ? V3{1.25f, 1.35f, 1.45f} : V3{.7f, .84f, 1.f}) : (lit ? V3{1.55f, 1.6f, 1.7f} : V3{.6f, .7f, .88f});
                float size = (.07f + .08f * u(h, 4)) * (mini ? 1.4f : 1.f) * (1 + .3f * age);  // the jet breaks into spray as it falls
                // Streak along the velocity (three samples over ~1/25 s) so the jet reads as running water.
                V3 vel = v + V3{0, -9.8f * age, 0};
                for (int k = 0; k < 3; k++) push(p - vel * (.014f * float(k)), size, c, (.9f - .22f * float(k)) * smooth(age * 12), 0);
                if (i % 6 == 0) push(p, mini ? .05f : .045f, drop, .8f, 1);
                continue;
            }
            float v0 = std::sqrt(2 * 9.8f * B.height * .8f) * (.55f + .45f * u(h, 1));
            V3 dir = normalize(V3{0, 1, 0} + sd * ((u(h, 2) - .5f) * .5f) + fw * ((u(h, 3) - .5f) * .35f + .05f));
            V3 p = base + dir * (v0 * age); p.y -= 4.9f * age * age;
            if (p.y < wl || age > 2.2f) continue;
            push(p, (mini ? .05f : .035f) * (.7f + .6f * u(h, 4)), drop, .7f * (1 - age / 2.2f) * (mini ? .6f : 1.f), 1);
        }
    }

    // Surfacing: white water rolls off the head first, then along the back.
    if (s > .8f && s < 4.5f) for (int i = 0; i < 30; i++) {
        uint32_t h = shuffleKey(key ^ (0xf0a3u + uint32_t(i)));
        float zz = mix(-.5f, .75f, u(h, 0)), sgn = (i & 1) ? 1.f : -1.f;
        float age = s - .8f - (.75f - zz) * .55f;
        if (age < 0 || age > 2.4f) continue;
        V3 p = at(ps, {sgn * (.25f + .04f * u(h, 1)), 0, zz}) + side * (sgn * .5f * age);
        p.y = wl + .03f + .05f * u(h, 2);
        push(p, .15f + .2f * u(h, 3) + .12f * age, {1.15f, 1.13f, 1.12f}, .42f * (1 - age / 2.4f) * smooth(age * 4), 0);
    }
    // Water sheeting off the back as it rises.
    if (s > 1.f && s < 4.f) for (int i = 0; i < 36; i++) {
        uint32_t h = shuffleKey(key ^ (0x3c6eu + uint32_t(i) * 0x85ebu));
        float tl = 1.f + 2.f * u(h, 0), age = s - tl;
        if (age < 0 || age > .9f) continue;
        Pose pl = pose(tl, path, wl);
        V3 p = at(pl, {(u(h, 1) - .5f) * .3f, .21f, mix(-.4f, .6f, u(h, 2))}) + side * ((u(h, 1) - .5f) * .8f * age);
        p.y -= 4.9f * age * age;
        if (p.y < wl) continue;
        push(p, mini ? .045f : .03f, drop * .6f, .6f, 1);
    }
    // Bow wave while cruising.
    const float te = flukeEntry();
    if (s > 2.2f && s < kDiveAt + 1.f) for (int i = 0; i < 14; i++) {
        float age = fract(s * .9f + i / 14.f) * 1.1f, sgn = (i & 1) ? 1.f : -1.f;
        V3 p = at(ps, {0, -.02f, .86f}) + side * (sgn * .6f * age) - fwd * (.5f * age);
        p.y = wl + .05f;
        push(p, .2f + .3f * age, {1.12f, 1.1f, 1.1f}, .38f * (1 - age / 1.1f) * smooth((s - 2.2f) * 2) * smooth((kDiveAt + 1.f - s) * 2), 0);
    }
    // The roll: white water wells up on both sides where the arching back cuts the surface.
    if (s > kDiveAt && s < te + .5f) for (int i = 0; i < 48; i++) {
        uint32_t h = shuffleKey(key ^ (0x4d2bu + uint32_t(i) * 0x9e37u));
        float age = fract(s * 1.3f + u(h, 0)) * 1.2f, tl = s - age;
        if (tl < kDiveAt) continue;
        Pose pl = pose(tl, path, wl);
        // The point of the spine that was at the waterline then.
        float zc = 2.f;
        for (int k = 0; k + 1 < kWhaleJoints; k++)
            if ((pl.joint[size_t(k)].y - (wl - .7f)) * (pl.joint[size_t(k) + 1].y - (wl - .7f)) <= 0) { zc = kWhaleSpine[k + 1]; break; }
        if (zc > 1.f) continue;
        float sgn = (i & 1) ? 1.f : -1.f;
        V3 p = at(pl, {sgn * .22f, 0, zc + .1f * u(h, 1)}) + rootDir(pl, {1, 0, 0}) * (sgn * (.5f + .8f * age));
        p.y = wl + .03f + .12f * age * (1 - age / 1.2f);
        push(p, .12f + .25f * age, {1.1f, 1.09f, 1.09f}, .3f * (1 - age / 1.2f) * smooth(age * 6), 0);
    }
    // Fluke-up: water streams and drips from the trailing edge.
    if (s > te - 3.5f && s < te + .6f) for (int i = 0; i < 60; i++) {
        uint32_t h = shuffleKey(key ^ (0x9b1du + uint32_t(i) * 0x27d4eb2du));
        float age = fract(s * 1.7f + u(h, 1)) * .8f, tl = s - age;
        if (tl < te - 3.5f || tl > te) continue;
        V3 e = at(pose(tl, path, wl), whaleFlukeEdge(u(h, 0)));
        if (e.y < wl + .05f) continue;
        V3 p = e; p.y -= 4.9f * age * age;
        if (p.y < wl) continue;
        push(p, mini ? .05f : .032f, drop * .8f, .75f, 1);
        if (i % 3 == 0) push(p + V3{0, .12f, 0}, .08f, spray, .3f, 0);
    }
    // The flukes slip under: a crown of water thrown up along their span, a burst of mist, then a slick of foam (the
    // "footprint") that spreads and fades.
    if (s > te - .25f && s < te + 4.5f) {
        Pose pe = pose(te, path, wl);
        V3 c = at(pe, {0, .02f, -.79f}); c.y = wl;
        V3 span = rootDir(pe, {1, 0, 0}); span.y = 0; span = normalize(span);
        V3 ahead = normalize(cross(span, {0, 1, 0}));
        const float halfSpan = .34f * kWhaleScale;
        for (int i = 0; i < 320; i++) {   // the crown: drops and torn sheets of water
            uint32_t h = shuffleKey(key ^ (0x77e1u + uint32_t(i) * 0x2c1b3c6du));
            float along = (u(h, 0) * 2 - 1), t0 = te - .22f + .3f * u(h, 1) + .12f * std::fabs(along), a = s - t0;
            if (a < 0) continue;
            float fling = u(h, 2), vUp = 2.2f + 3.6f * fling * fling, vOut = .4f + 1.4f * u(h, 3);
            V3 o0 = c + span * (along * halfSpan * .9f) + ahead * ((u(h, 4) - .5f) * .8f);
            V3 out = normalize(span * (along * .8f) + ahead * ((u(h, 5) - .5f) * 2.f) + V3{0, .001f, 0});
            V3 p = o0 + out * (vOut * a) + V3{wind * .15f * a * a, vUp * a - 4.9f * a * a, 0};
            if (p.y < wl) {   // where it falls back: a short-lived ring of white
                float land = 2 * vUp / 9.8f, b = a - land;
                if (b < .6f && i % 3 == 0) { V3 q = o0 + out * (vOut * land); q.y = wl + .05f; push(q, .15f + .4f * b, spray, .4f * (1 - b / .6f), 0); }
                continue;
            }
            bool lit = u(h, 6) < .45f;
            V3 col = mini ? (lit ? V3{1.25f, 1.3f, 1.4f} : V3{.85f, .9f, 1.f}) : (lit ? V3{1.7f, 1.6f, 1.5f} : V3{.75f, .82f, .95f});
            float sz = (i % 4 == 0 ? .2f + .25f * a : .05f + .05f * u(h, 7)) * (mini ? 1.3f : 1.f);
            push(p, sz, i % 4 == 0 ? col : drop, i % 4 == 0 ? .35f * smooth((1.4f - a) * 2) : .85f, i % 4 == 0 ? 0 : 1);
        }
        for (int i = 0; i < 60; i++) {   // mist rising off the crown
            uint32_t h = shuffleKey(key ^ (0x5115u + uint32_t(i) * 0x6b43a9b5u));
            float a = s - te + .1f - .4f * u(h, 0);
            if (a < 0 || a > 2.5f) continue;
            V3 p = c + span * ((u(h, 1) * 2 - 1) * halfSpan * (.6f + .2f * a)) + ahead * ((u(h, 2) - .5f) * (.5f + .5f * a));
            p.y = wl + (.6f + 1.2f * u(h, 3)) * (1 - std::exp(-2.f * a)); p.x += wind * .3f * a;
            push(p, (.18f + .3f * a) * (mini ? 1.2f : 1.f), mini ? spray : V3{1.f, .98f, .98f}, .22f * smooth(a * 5) * (1 - a / 2.5f), 0);
        }
        if (s > te) for (int i = 0; i < 70; i++) {   // the slick: a thin, lacy patch of foam lying on the water
            uint32_t h = shuffleKey(key ^ (0x3f1au + uint32_t(i) * 0x7feb352du));
            float a = s - te, ang = u(h, 0) * TAU, r = std::sqrt(u(h, 1));
            V3 p = c + span * (std::cos(ang) * r * (halfSpan * .8f + .6f * a)) + ahead * (std::sin(ang) * r * (1.f + .5f * a));
            p.y = wl + .02f;
            push(p, .18f + .22f * u(h, 2) + .08f * a, {1.08f, 1.07f, 1.07f}, .2f * smooth(a * 3) * (1 - a / 4.5f), 0);
        }
    }
}

} // namespace wp
