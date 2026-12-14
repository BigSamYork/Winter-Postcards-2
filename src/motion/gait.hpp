#pragma once
// Winter Postcards 2 (3D): Biomechanical human walking gait post-solver (see studies/r1/s11/gait-study.md).
// Refines walking poses with distinct Adult vs. Child gaits, per-person archetypes (brisk, leisurely, trudger,
// loaded, jolly Santa, nimble elf), heel-strike/toe-off ankle rocker, pelvic-thoracic counter-rotation, and
// natural looking-around head life while preserving exact planted-foot ground contact at y = 0.
#include "../core/math.hpp"
#include "../core/random.hpp"
#include "rig.hpp"
#include <cmath>
#include <algorithm>

namespace wp {

enum class GaitArchetype : uint8_t { Brisk, Stroller, Trudger, Loaded, Child, Santa, Elf };

struct GaitProfile {
    GaitArchetype kind = GaitArchetype::Brisk;
    float counterYaw = 0.08f;     // pelvic-thoracic counter-rotation amplitude (rad)
    float pelvicRoll = 0.032f;    // swing-side hip drop (rad)
    float trunkLean  = 0.025f;    // subtle forward lean when walking (rad)
    float headScan   = 0.14f;     // natural looking-around amplitude (rad)
    float heelPitch  = 0.24f;     // dorsiflexion at heel strike (rad)
    float toePitch   = 0.34f;     // plantarflexion at toe-off (rad)
    float childBounce = 0.0f;     // lively vertical spring & playful tilt for children
    float armFlex    = 0.14f;     // natural soft elbow bend enhancement
};

inline GaitProfile gaitProfileFor(int group, unsigned model, uint32_t seed, float headY) {
    GaitProfile g;
    uint32_t h = shuffleKey(seed ^ (model * 0x9e3779b9u) ^ uint32_t(group * 0x517cc1b7u));
    float r0 = hash01(h ^ 1u), r1 = hash01(h ^ 2u);
    if (group == 3) { // Workshop Elf
        g.kind = GaitArchetype::Elf;
        g.counterYaw = 0.11f; g.pelvicRoll = 0.042f; g.trunkLean = 0.035f; g.headScan = 0.22f;
        g.heelPitch = 0.26f; g.toePitch = 0.40f; g.childBounce = 0.012f;
        return g;
    }
    if (group == 2 && model == 2) { // Santa
        g.kind = GaitArchetype::Santa;
        g.counterYaw = 0.065f; g.pelvicRoll = 0.048f; g.trunkLean = -0.015f; g.headScan = 0.16f;
        g.heelPitch = 0.18f; g.toePitch = 0.24f;
        return g;
    }
    if (headY < 1.32f) { // Children walk distinctly differently from adults!
        g.kind = GaitArchetype::Child;
        g.counterYaw = 0.13f + 0.04f * r0;
        g.pelvicRoll = 0.052f + 0.015f * r1;
        g.trunkLean  = 0.045f + 0.02f * r0;
        g.headScan   = 0.28f + 0.12f * r1;
        g.heelPitch  = 0.22f;
        g.toePitch   = 0.42f;
        g.childBounce = 0.014f + 0.008f * r0;
        return g;
    }
    // Adults: distinct per-person archetype seeded by actor id & visit.
    int pick = int(h % 4u);
    if (group == 2 && model == 7) pick = 0;       // Claudia: brisk confident strider
    else if (group == 1 && model == 35) pick = 2; // Wreath hanger: snow-trudger
    switch (pick) {
    case 0: // Brisk strider
        g.kind = GaitArchetype::Brisk;
        g.counterYaw = 0.095f + 0.025f * r0; g.pelvicRoll = 0.034f; g.trunkLean = 0.022f;
        g.headScan = 0.11f; g.heelPitch = 0.28f; g.toePitch = 0.38f; break;
    case 1: // Leisurely stroller
        g.kind = GaitArchetype::Stroller;
        g.counterYaw = 0.065f; g.pelvicRoll = 0.040f; g.trunkLean = 0.0f;
        g.headScan = 0.24f + 0.08f * r1; g.heelPitch = 0.18f; g.toePitch = 0.24f; break;
    case 2: // Bundled snow-trudger
        g.kind = GaitArchetype::Trudger;
        g.counterYaw = 0.075f; g.pelvicRoll = 0.046f; g.trunkLean = 0.018f;
        g.headScan = 0.12f; g.heelPitch = 0.20f; g.toePitch = 0.30f; break;
    default: // Loaded / careful walker
        g.kind = GaitArchetype::Loaded;
        g.counterYaw = 0.050f; g.pelvicRoll = 0.026f; g.trunkLean = 0.010f;
        g.headScan = 0.09f; g.heelPitch = 0.16f; g.toePitch = 0.22f; break;
    }
    return g;
}

// Applies subtle biomechanical ankle rocker (on lifted/swinging feet only!), pelvic-thoracic counter-rotation,
// and child-vs-adult posture/bounce nuances directly onto a 17-bone human ActorDraw pose.
// Strictly preserves planted stance soles on y = 0.
template <class FrameT, class RotFn>
inline void applyBiomechanicalGait(FrameT* bones, const Bind& bind, float t, uint32_t seed, int group, unsigned model,
                                   float scale, RotFn&& makeRot) {
    using VecT = std::decay_t<decltype(bones[0].offset)>;
    const float headY = bind[HEAD].y;
    const GaitProfile g = gaitProfileFor(group, model, seed, headY);
    auto toV3 = [](const VecT& a) -> V3 { return {a.x, a.y, a.z}; };
    auto fromV3 = [](V3 a) -> VecT { return {a.x, a.y, a.z}; };

    // Estimate stride phase & activity from the two feet's relative fore-aft separation and swing lift in actor space.
    V3 lSole = toV3(bones[LANKLE](fromV3(bind[LSOLE])));
    V3 rSole = toV3(bones[RANKLE](fromV3(bind[RSOLE])));
    float strideZ = lSole.z - rSole.z;                        // >0: left foot forward, <0: right foot forward
    float liftL = std::max(0.f, lSole.y - 0.008f);            // height above planted snow
    float liftR = std::max(0.f, rSole.y - 0.008f);
    float activity = clamp((std::fabs(strideZ) * 2.8f + (liftL + liftR) * 14.f), 0.f, 1.f);
    if (activity < 0.06f) return;                             // standing still: leave pose untouched

    float phaseSign = clamp(strideZ * 4.5f, -1.f, 1.f);       // smooth [-1, +1] stride phase
    float ph = float((seed ^ (model * 37u)) & 255u) * 0.05f;

    // 1. Ankle rocker: for children & elves, pitch a lifted swing foot (adults already run a full 4-phase heel-strike /
    //    flat-foot / forefoot heel-off / swing ankle rocker inside Cast::Rig::walkFoot and village_pose::walking!).
    if (headY < 1.30f) {
        for (int side = 0; side < 2; side++) {
            int an = side ? RANKLE : LANKLE;
            float lift = side ? liftR : liftL;
            if (lift <= 0.004f) continue;                         // planted foot: 0 pitch change!
            float swWeight = smoothstep(0.004f, 0.024f, lift);
            float relZ = side ? -strideZ : strideZ;               // >0: this foot is ahead of the other
            float pitch = relZ > 0.f ? (-g.heelPitch * clamp(relZ * 3.8f, 0.f, 1.f))
                                     : ( g.toePitch  * clamp(-relZ * 4.2f, 0.f, 1.f));
            pitch *= swWeight * activity;
            V3 pivot = toV3(bones[an](fromV3(bind[an])));
            auto dR = makeRot(pitch, 0.f, 0.f);
            bones[an].r = bones[an].r * dR;
            bones[an].offset = fromV3(pivot - toV3(bones[an].r(fromV3(bind[an]))));
        }
    }

    // 2. Pelvic-thoracic counter-rotation, trunk lean & child-vs-adult lively bounce (upper body only; hips/legs stay locked!).
    float counter = g.counterYaw * phaseSign * activity;
    float chestRoll = g.pelvicRoll * (liftL > liftR ? 1.f : -1.f) * smoothstep(0.005f, 0.03f, std::fabs(liftL - liftR)) * activity;
    float bounceY = g.childBounce * std::fabs(std::sin(t * 7.2f + ph)) * activity;
    float lean = g.trunkLean * activity;

    // Apply subtle counter-twist + lean onto CHEST, carrying HEAD, shoulders and arms cleanly.
    V3 chPivot = toV3(bones[CHEST](fromV3(bind[CHEST])));
    auto chDelta = makeRot(lean, -counter, chestRoll);
    auto applyUpper = [&](int bIdx, auto extraRot, V3 extraOff) {
        V3 p0 = toV3(bones[bIdx](fromV3(bind[bIdx])));
        V3 rel = p0 - chPivot;
        V3 p1 = chPivot + toV3(chDelta(fromV3(rel))) + extraOff;
        bones[bIdx].r = chDelta * bones[bIdx].r * extraRot;
        bones[bIdx].offset = fromV3(p1 - toV3(bones[bIdx].r(fromV3(bind[bIdx]))));
    };
    auto idRot = makeRot(0.f, 0.f, 0.f);
    applyUpper(CHEST, idRot, {0.f, bounceY, 0.f});
    // Head: counter-stabilize gaze slightly + curious looking-around scan (livelier for children & strollers).
    float scan = g.headScan * std::sin(t * (g.kind == GaitArchetype::Child ? 1.45f : 0.65f) + ph)
               * (0.5f + 0.5f * std::sin(t * 0.37f + ph * 1.7f)) * activity;
    float tilt = (g.kind == GaitArchetype::Child ? 0.07f : 0.025f) * std::sin(t * 1.1f + ph * 2.3f) * activity;
    applyUpper(HEAD, makeRot(0.f, counter * 0.55f + scan, tilt), {0.f, bounceY, 0.f});
    for (int bIdx : {LSHOULDER, LELBOW, LWRIST, RSHOULDER, RELBOW, RWRIST, HAIRA, HAIRB}) {
        applyUpper(bIdx, idRot, {0.f, bounceY, 0.f});
    }
    (void)scale;
}

} // namespace wp
