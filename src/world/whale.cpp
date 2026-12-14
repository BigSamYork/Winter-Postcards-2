#include "whale.hpp"
#include "../art/whale_model.hpp"
#include "../core/random.hpp"
#include <array>

namespace wp {
namespace {
struct Path { float x0, z0, dir, baseYaw; };
// Spine joint matrices (bone k = spine joint k, kWhaleSpine) and the joints' world positions.
struct Pose { std::array<M4, kWhaleJoints> bones; std::array<V3, kWhaleJoints> joint; };
struct Blow { float at, dur, height; int mist, drops; bool fountain; };
// First a grand V-shaped Bowhead fountain & condensing Arctic vapor plume, then two cruising spouts.
constexpr Blow kBlows[3] = {{1.95f, 1.75f, 4.9f, 280, 1100, true}, {5.55f, .85f, 2.8f, 180, 380, true}, {7.95f, .70f, 2.2f, 150, 280, true}};
constexpr float kDiveAt = 9.0f;     // the whale begins rolling into its fluke-up dive
constexpr float kCruise = .7f;      // m/s surface cruising speed

// Each appearance crosses the open lead obliquely (staying well inside z in [-23.4, -16.8], clear of floes at -24
// and the shore bank at -13) so BOTH arms of the Bowhead's twin V-spout and the full 3.4 m span of the diving flukes
// read clearly in 3/4 view rather than edge-on!
Path pathFor(int n, uint32_t seed) {
    uint32_t h = shuffleKey(seed ^ (0x5a17e3u + uint32_t(n) * 0x9e3779b9u));
    float dir = (h & 8u) ? 1.f : -1.f;
    // Center the crossing in the wide unobstructed open-water channel (clear of foreground bears!)
    float middle = (dir > 0 ? -2.2f : 1.2f) + (hash01(h) - .5f) * 1.8f;
    float baseYaw = dir * (PI * .5f - .52f);
    float zStart = -22.0f + (hash01(h ^ 0x77u) - .5f) * .8f;
    return {middle - dir * 5.8f, zStart, dir, baseYaw};
}

// Smooth whole-body dive roll & ventral-arch curve: as the whale begins its dive at kDiveAt, the head pitches
// steeply downward (-80 deg) slightly ahead of the caudal peduncle while banking ~20 deg further obliquely so the
// wide horizontal flukes present a clear 3/4 silhouette. Because ph_head <= ph_tail throughout, the tail stays
// straight or gently arched backward (NEVER bent toward the head!) and waggles smoothly as it enters the water.
Pose pose(float t, const Path& p, float wl) {
    const float S = kWhaleScale, nose = kWhaleSpine[0];
    const float rise = ease(sat(t / 2.2f));
    const float dt = std::max(0.f, t - kDiveAt);
    const float diveRoll = ease((dt - 0.25f) / 3.45f);
    const float swim = rise * (1.f - diveRoll);
    const float tilt = (.14f * (1.f - ease(sat((t - 1.6f) / 2.2f))) + .025f) * (1.f - diveRoll);

    // Gentle oblique turn (~18 deg) into the deeper channel during the dive so the wide flukes show clearly!
    const float yaw = p.baseYaw - p.dir * (0.32f * smooth(dt / 3.2f));
    const V3 horizFwd{std::sin(yaw), 0.f, std::cos(yaw)};
    const V3 up{0.f, 1.f, 0.f};

    constexpr float kDiveAngle = -1.40f; // -80.2 deg steep dive
    const float archUp = 0.30f * smooth(dt / 1.7f) * (1.f - smooth((dt - 2.7f) / 1.9f));
    const float sinkS  = std::max(0.f, dt - 1.60f);
    const float sinkDist = 1.66f * (sinkS * sinkS / (1.35f + sinkS));
    const float sHoriz = kCruise * t + 0.36f * smooth(dt / 2.4f) + std::cos(kDiveAngle) * sinkDist;
    const float yRoot  = wl - .80f - 2.8f * (1.f - rise) + .05f * std::sin(t * 1.3f) * swim
                       + archUp + std::sin(kDiveAngle) * sinkDist;

    // Gentle backward bend (+pitch = away from the head!) + bold, unmistakable caudal tail waggle as it enters the water!
    const float backBias = 0.14f * smooth((dt - 1.3f) / 1.0f) * (1.f - smooth((dt - 3.6f) / 1.3f));
    const float wagEnv   = smooth((dt - 1.75f) / 0.55f) * (1.f - smooth((dt - 5.20f) / 0.85f));
    // Sweeps the entire caudal peduncle & flukes smoothly between straight (0 deg) and bent-back (+39 deg) (~1.4 Hz)!
    const float wagPhase = (dt - 1.85f) * 8.8f;
    const float wagWave  = std::sin(wagPhase);
    const float tailFlex = backBias + wagEnv * (0.34f + 0.34f * wagWave);

    std::array<float, kWhaleJoints - 1> ph{};
    for (int k = 0; k < kWhaleJoints - 1; k++) {
        float zm = (kWhaleSpine[k] + kWhaleSpine[k + 1]) * .5f;
        float uAp = (nose - zm) / (nose - kWhaleSpine[kWhaleJoints - 1]);
        float segRoll = ease((dt - 0.12f - 1.05f * uAp) / 2.65f);
        float tail = sat(-zm / .86f);
        float cruiseStroke = (.05f * tail + .10f * tail * tail) * std::sin(t * 2.6f + zm * 3.f) * swim;
        ph[size_t(k)] = kDiveAngle * segRoll + tilt + cruiseStroke + std::pow(tail, 1.25f) * tailFlex;
        if (k >= kWhaleRoot && diveRoll > 0.02f && ph[size_t(k)] < ph[size_t(k - 1)]) {
            ph[size_t(k)] = mix(ph[size_t(k)], ph[size_t(k - 1)], diveRoll);
        }
    }

    Pose o;
    auto along = [&](float a) { return horizFwd * std::cos(a) + up * std::sin(a); };
    const V3 travelDir{std::sin(p.baseYaw), 0.f, std::cos(p.baseYaw)};
    o.joint[kWhaleRoot] = V3{p.x0, yRoot, p.z0} + travelDir * sHoriz;
    for (int k = kWhaleRoot - 1; k >= 0; k--)
        o.joint[size_t(k)] = o.joint[size_t(k) + 1] + along(ph[size_t(k)]) * ((kWhaleSpine[k] - kWhaleSpine[k + 1]) * S);
    for (int k = kWhaleRoot + 1; k < kWhaleJoints; k++)
        o.joint[size_t(k)] = o.joint[size_t(k) - 1] - along(ph[size_t(k) - 1]) * ((kWhaleSpine[k - 1] - kWhaleSpine[k]) * S);

    const float baseRoll = .03f * std::sin(t * .9f) * (1.f - diveRoll);
    for (int k = 0; k < kWhaleJoints; k++) {
        float psi = k == 0 ? ph[0] : k == kWhaleJoints - 1 ? ph[size_t(k) - 1] : (ph[size_t(k) - 1] + ph[size_t(k)]) * .5f;
        float tailFrac = sat(-kWhaleSpine[k] / .86f);
        float segYaw  = yaw + wagEnv * (tailFrac * tailFrac) * 0.22f * std::cos(wagPhase);
        float segRoll = baseRoll + wagEnv * (tailFrac * tailFrac) * 0.20f * std::sin(wagPhase + .6f);
        o.bones[size_t(k)] = M4::translate(o.joint[size_t(k)]) * M4::rotate(Q::ry(segYaw) * Q::rx(-psi) * Q::rz(segRoll)) *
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
        Path p{0, 0, 1, PI * .5f - .50f}; bool up = false;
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

    // Realistic Bowhead Whale Blow & Water Fountain:
    //   1) Authentic paired V-spout columns erupting from the left & right blowholes ({+-0.024, 0.236, 0.305} in model space)
    //      at Bowhead's signature ~18 deg outward V-angle, with explosive initial chuff pressure & tapering breath;
    //   2) Pressurized white seawater collar blasted off the blowhole splash-guard as the breath breaks the surface;
    //   3) Aerodynamic-drag water fountain jets that rocket upward fast, decelerate & atomize into a feathery sunlit crown,
    //      streak downward under gravity, and splash into crisp expanding foam rings on the dark Arctic water;
    //   4) Cylindrical/Gaussian turbulent condensing Arctic vapor clouds (zero boxy corners!) with buoyant thermal rise,
    //      downwind drift, warm low-sun rim scattering, and cool pearlescent core self-shadowing.
    for (int b = 0; b < 3; b++) {
        const Blow& B = kBlows[b];
        if (s < B.at || s > B.at + B.dur + 6.2f) continue;

        // Exhalation pressure envelope: explosive initial chuff [0..0.16], sustained blast, smooth taper [0.72..1.0].
        auto pressureAt = [](float frac) {
            return smooth(frac / .12f) * (1.f - .38f * smooth((frac - .68f) / .32f));
        };

        // 1) Pressurized blowhole lip collar foam & blasted surface spray:
        if (s <= B.at + B.dur + .9f) {
            const int nCollar = b == 0 ? 44 : 24;
            for (int i = 0; i < nCollar; i++) {
                uint32_t h = shuffleKey(key ^ (0x19a3u + uint32_t(b) * 313u + uint32_t(i) * 73u));
                float frac = u(h, 0);
                float tl = B.at + B.dur * frac, age = s - tl;
                if (age < 0.f || age > .75f) continue;
                Pose pl = pose(tl, path, wl);
                float lobe = (i & 1) ? 1.f : -1.f;
                V3 hole = at(pl, {lobe * .034f, .236f, .305f});
                V3 sd = rootDir(pl, {1, 0, 0}), fw = rootDir(pl, {0, 0, 1});
                float ang = u(h, 1) * TAU;
                V3 rad = sd * (std::cos(ang) * 1.1f + lobe * .48f) + fw * std::sin(ang);
                float pr = pressureAt(frac);
                V3 p = hole + rad * ((.08f + .68f * age) * (.7f + .5f * u(h, 2))) + V3{0, (.40f + .48f * pr) * age - 2.6f * age * age, 0};
                p.y = std::max(p.y, wl + .04f);
                float sz = (.15f + .30f * age) * (mini ? 1.2f : 1.f);
                push(p, sz, V3{1.16f, 1.18f, 1.24f}, .85f * pr * smooth(age * 16.f) * (1.f - age / .75f), 4);
            }
        }

        // 2) Condensing Arctic vapor plume: TWO DISTINCT, WIDE-SEPARATED V-SHAPED COLUMNS (~30 deg V-divergence
        //    with crisp narrow columns so a wide open V-cleft of sky stays visible right down the center between the
        //    left and right spouts!).
        for (int i = 0; i < B.mist; i++) {
            uint32_t h = shuffleKey(key + uint32_t(b) * 977u + uint32_t(i));
            float frac = std::pow(u(h, 0), .86f);
            float tl = B.at + B.dur * frac, age = s - tl;
            float life = (b == 0 ? 4.6f : 3.0f) + 1.3f * u(h, 1);
            if (age < 0.f || age > life) continue;

            Pose pl = pose(tl, path, wl);
            float lobe = (i & 1) ? 1.f : -1.f; // Paired left & right Bowhead blowholes!
            V3 sd = rootDir(pl, {1, 0, 0}), fw = rootDir(pl, {0, 0, 1});
            // Guarantee wide camera-visible V-divergence: sd + path.dir*fw*0.55 aligns ~0.98 with world X!
            V3 splayDir = normalize(sd + fw * (path.dir * .58f));
            V3 base = at(pl, {lobe * .045f, .236f, .305f}) + splayDir * (lobe * .12f);
            float vSplay = (.58f + .06f * u(h, 2)) * lobe;
            V3 axis = normalize(V3{0, 1, 0} + splayDir * vSplay + fw * .05f);
            V3 ortho1 = normalize(cross(axis, fw));
            V3 ortho2 = cross(axis, ortho1);

            float pr = pressureAt(frac);
            float reach = B.height * (.72f + .34f * u(h, 2)) * (.82f + .22f * pr);
            float kDrag = 2.25f;
            float along = reach * (1.f - std::exp(-kDrag * age)) + .16f * age;
            float heightFrac = sat(along / std::max(reach, 1.f));

            // Keep each V-arm full-bodied yet separated so a clear V-cleft of sky opens between the two billowing clouds!
            float scale = B.height / 5.0f * .78f + .20f;
            float crownBillow = smoothstep(.28f, .96f, heightFrac);
            float coneR = (.055f + .16f * heightFrac + .42f * crownBillow + .16f * std::max(0.f, age - .7f)) * scale;
            float gaussR = std::min(1.25f, std::sqrt(-std::log(std::max(.05f, u(h, 4)))) * .52f);
            float theta = u(h, 5) * TAU + age * (1.1f * lobe);
            V3 radial = (ortho1 * std::cos(theta) + ortho2 * std::sin(theta)) * (coneR * gaussR)
                      + splayDir * (lobe * .28f * crownBillow * scale);
            V3 eddy = V3{
                .12f * std::sin(age * 2.4f + u(h, 6) * TAU),
                .10f * std::cos(age * 1.9f + u(h, 1) * TAU),
                .11f * std::sin(age * 2.1f + u(h, 2) * TAU)
            } * (crownBillow * age);

            V3 p = base + axis * along + radial + eddy;
            p.x += wind * (.28f * age + .16f * age * age);
            float settle = std::max(0.f, age - 1.8f);
            p.y -= .065f * settle * settle;
            if (p.y < wl + .04f) continue;

            float size = (.18f + .24f * heightFrac + .48f * crownBillow * std::pow(age, .68f)) * scale * (.85f + .34f * u(h, 3)) * (mini ? 1.15f : 1.f);
            float sunRim = sat(.24f + .54f * crownBillow + .30f * std::cos(theta) * gaussR);
            V3 coreCol = mini ? V3{.52f, .60f, .74f} : V3{.46f, .56f, .72f};
            V3 rimCol  = mini ? V3{1.22f, 1.22f, 1.26f} : V3{1.42f, 1.36f, 1.28f};
            V3 c = mix(coreCol, rimCol, sunRim);

            float jetDense = 1.f + .80f * (1.f - crownBillow);
            float alpha = .92f * jetDense * pr * smooth(age * 10.f) * std::pow(1.f - age / life, 1.12f);
            push(p, size, c, alpha, 4);
        }

        // 3) Pressurized Twin V-Fountain Liquid Core & Dispersed Falling Spray Curtain + Frothy Sea-Surface Impacts:
        for (int i = 0; i < B.drops; i++) {
            uint32_t h = shuffleKey(key ^ (uint32_t(b) * 0x51edu + uint32_t(i) * 0x2545f491u));
            float frac = u(h, 0);
            float tl = B.at + B.dur * frac, age = s - tl;
            if (age < 0.f || age > 3.5f) continue;

            Pose pl = pose(tl, path, wl);
            float lobe = (i & 1) ? 1.f : -1.f;
            V3 sd = rootDir(pl, {1, 0, 0}), fw = rootDir(pl, {0, 0, 1});
            V3 splayDir = normalize(sd + fw * (path.dir * .58f));
            V3 base = at(pl, {lobe * .045f, .236f, .305f}) + splayDir * (lobe * .12f);
            float pr = pressureAt(frac);

            // Twin V-fountain axes aligned with the wide-separated left & right vapor columns!
            float coneSpread = mix(.010f, .18f, std::pow(u(h, 1), 2.5f));
            float phi = u(h, 2) * TAU;
            V3 vAxis = normalize(V3{0, 1, 0} + splayDir * (lobe * (.56f + .05f * u(h, 7))) + fw * .05f);
            V3 o1 = normalize(cross(vAxis, fw)), o2 = cross(vAxis, o1);
            V3 dir = normalize(vAxis * std::cos(coneSpread) + (o1 * std::cos(phi) + o2 * std::sin(phi)) * std::sin(coneSpread));

            float kD = 1.08f + .58f * coneSpread;
            float targetH = B.height * (.60f + .44f * u(h, 3)) * (.82f + .22f * pr) * (1.f - .25f * coneSpread);
            float v0 = std::sqrt(2.f * 9.8f * targetH) * (1.f + .34f * kD);
            V3 vInit = dir * v0;

            float gTerm = 9.8f / kD;
            float expTerm = (1.f - std::exp(-kD * age)) / kD;
            V3 pos{
                base.x + vInit.x * expTerm + wind * (.26f * age * age),
                base.y + (vInit.y + gTerm) * expTerm - gTerm * age,
                base.z + vInit.z * expTerm
            };
            V3 vel{
                vInit.x * std::exp(-kD * age) + wind * (.52f * age),
                (vInit.y + gTerm) * std::exp(-kD * age) - gTerm,
                vInit.z * std::exp(-kD * age)
            };

            if (pos.y <= wl) {
                if (vel.y < -.6f) {
                    float dtOver = (wl - pos.y) / std::max(1.f, -vel.y);
                    if (dtOver >= 0.f && dtOver < .85f) {
                        V3 hit = pos + vel * (-dtOver);
                        hit.y = wl + .04f + .26f * dtOver * (1.f - dtOver / .85f);
                        float spSz = (.24f + .62f * dtOver) * (mini ? 1.15f : 1.f);
                        push(hit, spSz, V3{1.24f, 1.26f, 1.32f}, .88f * (1.f - dtOver / .85f), 4);
                    }
                }
                continue;
            }

            bool rising = vel.y > 0.f;
            bool sunSpark = u(h, 5) < .46f;
            V3 col = mini ? (sunSpark ? V3{1.18f, 1.22f, 1.30f} : V3{.56f, .68f, .84f})
                          : (sunSpark ? V3{1.34f, 1.36f, 1.42f} : V3{.50f, .62f, .80f});
            float sz = (rising ? (.048f + .038f * u(h, 4)) : (.034f + .028f * u(h, 4))) * (mini ? 1.2f : 1.f);
            float baseAlpha = (rising ? .74f : .52f) * pr * smooth(age * 18.f) * (1.f - smooth((age - 2.6f) / 1.0f));
            int nStreak = rising ? 3 : 2;
            for (int k = 0; k < nStreak; k++) {
                push(pos - vel * (.011f * float(k)), sz * (1.f - .12f * float(k)), col, baseAlpha * (1.f - .28f * float(k)), 3);
            }
            if (i % 6 == 0 && age < 2.3f) {
                push(pos, mini ? .028f : .022f, V3{1.32f, 1.28f, 1.22f}, .55f * pr * (1.f - age / 2.3f), 1);
            }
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
    if (s > te - .65f && s < te + 4.5f) {
        Pose pe = pose(te, path, wl);
        V3 c = at(pe, {0, .02f, -.79f}); c.y = wl;
        V3 span = rootDir(pe, {1, 0, 0}); span.y = 0; span = normalize(span);
        V3 ahead = normalize(cross(span, {0, 1, 0}));
        const float halfSpan = .43f * kWhaleScale;
        for (int i = 0; i < 520; i++) {   // prominent radial splash crown: arched white water sheets & spray ring!
            uint32_t h = shuffleKey(key ^ (0x77e1u + uint32_t(i) * 0x2c1b3c6du));
            float ringAng = u(h, 0) * TAU;
            float along = std::cos(ringAng);
            float t0 = te - .55f + .55f * u(h, 1) + .12f * std::fabs(along), a = s - t0;
            if (a < 0) continue;
            float fling = u(h, 2), vUp = 2.0f + 2.8f * fling * fling, vOut = 1.9f + 3.0f * u(h, 3);
            V3 radDir = normalize(span * (std::cos(ringAng) * 1.20f) + ahead * (std::sin(ringAng) * .85f));
            V3 o0 = c + span * (std::cos(ringAng) * halfSpan * .68f) + ahead * (std::sin(ringAng) * .48f);
            V3 p = o0 + radDir * (vOut * a) + V3{wind * .15f * a * a, vUp * a - 4.9f * a * a, 0};
            if (p.y < wl) {
                float land = 2 * vUp / 9.8f, b = a - land;
                if (b >= 0.f && b < .95f) {
                    V3 q = o0 + radDir * (vOut * land); q.y = wl + .05f;
                    push(q, .28f + .64f * b, V3{1.24f, 1.26f, 1.32f}, .86f * (1 - b / .95f), 4);
                }
                continue;
            }
            bool lit = u(h, 6) < .55f;
            V3 col = mini ? (lit ? V3{1.22f, 1.26f, 1.32f} : V3{.80f, .88f, .98f}) : (lit ? V3{1.36f, 1.38f, 1.44f} : V3{.70f, .80f, .96f});
            float sz = (i % 3 != 0 ? .22f + .32f * a : .036f + .032f * u(h, 7)) * (mini ? 1.2f : 1.f);
            push(p, sz, i % 3 != 0 ? col : V3{1.36f, 1.32f, 1.26f}, i % 3 != 0 ? .88f * smooth((1.45f - a) * 2.2f) : .78f, i % 3 != 0 ? 4 : 1);
        }
        for (int i = 0; i < 60; i++) {   // mist rising off the crown
            uint32_t h = shuffleKey(key ^ (0x5115u + uint32_t(i) * 0x6b43a9b5u));
            float a = s - te + .1f - .4f * u(h, 0);
            if (a < 0 || a > 2.5f) continue;
            V3 p = c + span * ((u(h, 1) * 2 - 1) * halfSpan * (.75f + .35f * a)) + ahead * ((u(h, 2) - .5f) * (.7f + .6f * a));
            p.y = wl + (.45f + .95f * u(h, 3)) * (1 - std::exp(-2.f * a)); p.x += wind * .3f * a;
            push(p, (.22f + .36f * a) * (mini ? 1.2f : 1.f), V3{1.02f, 1.04f, 1.10f}, .24f * smooth(a * 5) * (1 - a / 2.5f), 4);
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
