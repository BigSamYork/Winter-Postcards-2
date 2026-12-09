#include "whale.hpp"
#include "../art/whale_model.hpp"
#include "../core/random.hpp"
#include <array>

namespace wp {
namespace {
struct Path { float x0, z, dir; };
struct Pose { M4 root; std::array<M4, 4> bones; };
struct Blow { float at, dur, height; int mist, drops; bool fountain; };
// First a fountain of water from the blowhole, then two misty sprays while cruising.
constexpr Blow kBlows[3] = {{2.0f, 1.6f, 5.0f, 80, 900, true}, {5.6f, .7f, 2.6f, 120, 260, true}, {8.0f, .6f, 2.0f, 100, 200, true}};

// Each appearance crosses the open lead (clear of floes between z -24 and the bank at -13), centred so the
// blow, the cruise and the fluke-up all stay inside the picture, with the blow left of the low sun.
Path pathFor(int n, uint32_t seed) {
    uint32_t h = shuffleKey(seed ^ (0x5a17e3u + uint32_t(n) * 0x9e3779b9u));
    float dir = (h & 8u) ? 1.f : -1.f, middle = (dir > 0 ? 2.5f : -.5f) + (hash01(h) - .5f) * 3.f;
    return {middle - dir * 6.3f, -20.5f + (hash01(h ^ 0x77u) - .5f) * 1.4f, dir};
}

Pose pose(float t, const Path& p, float wl) {
    float rise = ease(sat(t / 2.2f)), dive = ease(sat((t - 9.5f) / 2.4f)), sink = ease(sat((t - 9.5f) / 4.6f));
    float y = wl - 2.8f + 2.48f * rise - 2.9f * sink + .06f * std::sin(t * 1.3f) * rise * (1 - dive);
    // Head first: nose up while surfacing and blowing (the smile and white chin show), then level.
    float headUp = .34f * (1 - ease(sat((t - 1.6f) / 2.2f))) + .07f;
    float pitch = headUp + .035f * std::sin(t * 1.3f + 1) * (1 - dive) - 1.1f * dive;  // + = nose up
    float x = p.x0 + p.dir * .9f * t;
    Pose o;
    o.root = M4::translate({x, y, p.z}) * M4::rotate(Q::ry(p.dir * PI * .5f) * Q::rx(-pitch) * Q::rz(.03f * std::sin(t * .9f))) *
             M4::scale(V3{1, 1, 1} * kWhaleScale);
    // Tail stroke with a phase lag down the stock; curls up for the fluke-up dive, then the flukes flick under.
    float swim = rise * (1 - dive), ph = t * 2.6f;
    float a1 = .10f * std::sin(ph) * swim + .14f * dive;
    float a2 = .12f * std::sin(ph - .7f) * swim + .2f * dive;
    float a3 = .18f * std::sin(ph - 1.4f) * swim + .32f * dive - .55f * ease(sat((t - 13.f) / 1.2f));
    auto hinge = [](int b, float a) { V3 j = whaleJoint(b); return M4::translate(j) * M4::rotate(Q::rx(a)) * M4::translate(j * -1.f); };
    o.bones[0] = M4{};
    o.bones[1] = hinge(1, a1);
    o.bones[2] = o.bones[1] * hinge(2, a2);
    o.bones[3] = o.bones[2] * hinge(3, a3);
    return o;
}
V3 at(const Pose& p, int bone, V3 model) { return p.root.point(p.bones[size_t(bone)].point(model)); }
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
    V3 side = normalize(ps.root.dir({1, 0, 0})), fwd = normalize(ps.root.dir({0, 0, 1}));
    const V3 spray = mini ? V3{1.22f, 1.22f, 1.28f} : V3{2.1f, 1.9f, 1.72f};      // back-lit mist (glows) / cotton wool
    const V3 drop = mini ? V3{1.1f, 1.1f, 1.2f} : V3{2.6f, 1.9f, 1.3f};         // sun-struck droplets / glass beads
    auto push = [&](V3 p, float size, V3 c, float a, int kind) {
        if (a <= .003f) return;
        Particle q; q.pos = p; q.size = size; q.color = c; q.alpha = std::min(a, 1.f); q.kind = kind; f.particles.push_back(q);
    };

    // The whale itself (skipped while fully under the opaque water).
    float top = std::max({at(ps, 0, {0, .24f, .1f}).y, at(ps, 0, {0, .15f, .6f}).y, at(ps, 3, whaleFlukeEdge(0)).y, at(ps, 3, whaleFlukeEdge(1)).y});
    if (mesh && top > wl - .05f) {
        int off = int(f.bones.size());
        for (int b = 0; b < 17; b++) f.bones.push_back(ps.root * (b < 4 ? ps.bones[size_t(b)] : M4{}));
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
            V3 base = at(pl, 0, whaleBlowhole());
            V3 sd = normalize(pl.root.dir({1, 0, 0})), fw = normalize(pl.root.dir({0, 0, 1}));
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
            V3 sd = normalize(pl.root.dir({1, 0, 0})), fw = normalize(pl.root.dir({0, 0, 1}));
            V3 base = at(pl, 0, whaleBlowhole());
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
        V3 p = at(ps, 0, {sgn * (.25f + .04f * u(h, 1)), 0, zz}) + side * (sgn * .5f * age);
        p.y = wl + .03f + .05f * u(h, 2);
        push(p, .15f + .2f * u(h, 3) + .12f * age, {1.15f, 1.13f, 1.12f}, .42f * (1 - age / 2.4f) * smooth(age * 4), 0);
    }
    // Water sheeting off the back as it rises.
    if (s > 1.f && s < 4.f) for (int i = 0; i < 36; i++) {
        uint32_t h = shuffleKey(key ^ (0x3c6eu + uint32_t(i) * 0x85ebu));
        float tl = 1.f + 2.f * u(h, 0), age = s - tl;
        if (age < 0 || age > .9f) continue;
        Pose pl = pose(tl, path, wl);
        V3 p = at(pl, 0, {(u(h, 1) - .5f) * .3f, .21f, mix(-.4f, .6f, u(h, 2))}) + side * ((u(h, 1) - .5f) * .8f * age);
        p.y -= 4.9f * age * age;
        if (p.y < wl) continue;
        push(p, mini ? .045f : .03f, drop * .6f, .6f, 1);
    }
    // Bow wave while cruising.
    if (s > 2.2f && s < 9.8f) for (int i = 0; i < 14; i++) {
        float age = fract(s * .9f + i / 14.f) * 1.1f, sgn = (i & 1) ? 1.f : -1.f;
        V3 p = at(ps, 0, {0, -.02f, .86f}) + side * (sgn * .6f * age) - fwd * (.5f * age);
        p.y = wl + .05f;
        push(p, .2f + .3f * age, {1.12f, 1.1f, 1.1f}, .38f * (1 - age / 1.1f) * smooth((s - 2.2f) * 2) * smooth((9.8f - s) * 2), 0);
    }
    // Fluke-up: water streams and drips from the trailing edge.
    if (s > 11.f && s < 14.8f) for (int i = 0; i < 44; i++) {
        uint32_t h = shuffleKey(key ^ (0x9b1du + uint32_t(i) * 0x27d4eb2du));
        float age = fract(s * 1.7f + u(h, 1)) * .8f, tl = s - age;
        if (tl < 11.f || tl > 13.9f) continue;
        V3 e = at(pose(tl, path, wl), 3, whaleFlukeEdge(u(h, 0)));
        if (e.y < wl + .05f) continue;
        V3 p = e; p.y -= 4.9f * age * age;
        if (p.y < wl) continue;
        push(p, mini ? .05f : .032f, drop * .8f, .75f, 1);
        if (i % 3 == 0) push(p + V3{0, .12f, 0}, .07f, spray, .3f, 0);
    }
    // The flukes slip under: a splash and a spreading patch of foam.
    if (s > 13.6f && s < kWhaleShow) {
        V3 entry = at(pose(13.9f, path, wl), 2, whaleJoint(3)); entry.y = wl;
        float a = s - 13.6f;
        for (int i = 0; i < 40; i++) {
            uint32_t h = shuffleKey(key ^ (0x77e1u + uint32_t(i)));
            float ang = u(h, 0) * TAU, v = 2.f + 2.f * u(h, 1), out = .6f + .8f * u(h, 2);
            V3 p = entry + V3{std::cos(ang) * out * a, v * a - 4.9f * a * a, std::sin(ang) * out * a * .6f};
            if (p.y < wl) continue;
            push(p, i % 2 ? .05f : .18f + .2f * a, i % 2 ? drop * .7f : spray, i % 2 ? .7f : .45f * (1 - a / 1.9f), i % 2 ? 1 : 0);
        }
        for (int i = 0; i < 12; i++) {
            float ang = i * TAU / 12, r = .6f + 1.4f * a;
            push(entry + V3{std::cos(ang) * r, .04f, std::sin(ang) * r * .5f}, .4f + .3f * a, {1.1f, 1.08f, 1.08f}, .45f * (1 - a / 1.9f), 0);
        }
    }
}

} // namespace wp
