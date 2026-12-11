// Adapter around the original choreography. Mirrors journey.hpp's per-card actor
// collection (collection + extras + wildlife calls + Rink/Glacier special cases).
#pragma warning(push, 0)
#pragma warning(disable : 4100 4189 4244 4245 4267 4305 4456 4457 4458 4459 4701 4702 4127 4310)
#include "upstream/WinterJourney/show_types.hpp"
#include "upstream/WinterJourney/visits.hpp"
#include "upstream/GlacierElves/work.hpp"
#include "upstream/WinterJourney/Cast/cast.hpp"
#include "upstream/WinterJourney/Wildlife/wildlife.hpp"
#include "upstream/WinterJourney/Wildlife/polar_wardrobe.hpp"
#include "upstream/WinterJourney/NorthVillage/village31.hpp"
#include "upstream/WinterJourney/NorthVillage/build_snowman.hpp"
#include "upstream/WinterJourney/Village/village.hpp"
#include "upstream/WinterJourney/Depot/performance.hpp"
#include "upstream/WinterJourney/SledHill/hill.hpp"
#include "upstream/WinterJourney/Superior/shore.hpp"
#pragma warning(pop)
#include "choreo.hpp"
#include "binds.hpp"
#include "gait.hpp"
#include "ski_hill.hpp"
#include "sled_hill.hpp"
#include "../world/banff_layout.hpp"

namespace wp {
namespace {
using namespace winter;
constexpr unsigned kShoreScarf = 200;  // model ids for Superior scarves (firstScarf, firstScarf+1)

winter::Camera lensForUp(int plate) {
    switch (plate) {
    case 4: return {275, 1020, 2.20f};
    case 11: return {344, 960, 2.03f};
    case 14: return {472, 1020, 2.14f};
    case 23: return {243, 1000, 2.0f};
    case 24: return {211, 900, 3.80f};
    case 25: return {355, 990, 1.60f};
    case 26: return {235, 960, 2.27f};
    case 28: return {153, 930, 1.56f};
    case 29: return {245, 1030, 1.96f};
    case 30: return {194, 920, 2.26f};
    case 31: return village31::camera;
    case 32: return {225, 960, 2.35f};
    case 33: return {248, 920, 1.92f};
    default: return {190, 1020, 2.14f};
    }
}

M4 toM4(const rink::Frame& f) {
    M4 m;
    m.m[0][0] = f.r.x.x; m.m[0][1] = f.r.y.x; m.m[0][2] = f.r.z.x; m.m[0][3] = f.offset.x;
    m.m[1][0] = f.r.x.y; m.m[1][1] = f.r.y.y; m.m[1][2] = f.r.z.y; m.m[1][3] = f.offset.y;
    m.m[2][0] = f.r.x.z; m.m[2][1] = f.r.y.z; m.m[2][2] = f.r.z.z; m.m[2][3] = f.offset.z;
    return m;
}

ActorDraw convert(const Draw& d, ActorGroup g) {
    ActorDraw a; a.group = g; a.model = d.model;
    for (size_t b = 0; b < 17; b++) a.bones[b] = toM4(d.pose.bones[b]);
    a.world = {d.pose.world.x, d.pose.world.y, d.pose.world.z}; a.yaw = d.pose.yaw; a.scale = d.scale;
    a.opacity = d.opacity; a.shadow = d.shadow; a.member = d.member; a.air = d.pose.air;
    return a;
}
ActorGroup groupOf(Group g) {
    switch (g) { case Group::Wildlife: return ActorGroup::Wildlife; case Group::Village: return ActorGroup::Village; case Group::Workshop: return ActorGroup::Workshop; default: return ActorGroup::Cast; }
}

const std::array<rink::Bind, 2>& elfBinds() {
    static const std::array<rink::Bind, 2> b{depot::cast[0], depot::cast[1]};
    return b;
}

const rink::Bind& rinkBind(int who) { return town::joints[who == 1 ? 6 : 7]; }

template <class T> V3 v3(const T& v) { return {v.x, v.y, v.z}; }

// Beats after which a piece stays on the tree: the glass as it settles on its bough, the strand once fully unrolled
// (before the hand lets go and returns), the garland once paid out to its last point.
constexpr float kGlassHung = 1.5f, kStrandHung = 4.75f, kGarlandHung = 3.45f;
constexpr float kNativityForward = .8f;  // see collection()

// The tree-prop bones 2..15 also carry the glass ball, the lamp strand and the garland while an elf holds them. The
// props mesh only has the hook ornaments, so for those moments the frames go to the world layer and the bones are parked.
template <class Poses> void elfHands(Poses& p, float clock, ElfTree& tree) {
    using namespace workshop;
    auto& bones = p[2].bones;
    for (int i = 0; i < 14; i++) {
        const auto& s = stations[i]; float beat = clock - visitStart(s.visit);
        if (beat < 0 || beat >= 6) continue;
        if (beat < 2.42f) {
            if (i % 7 >= 2 && beat >= .42f && beat < kGlassHung) tree.moving.push_back({ElfPieceKind::Glass, i, toM4(bones[size_t(2 + i)]), 0, 0});
        } else if (beat < kStrandHung) {
            tree.moving.push_back({ElfPieceKind::Strand, i, toM4(bones[size_t(2 + i)]), len(s.last - s.first), 0});
        }
        bones[size_t(2 + i)].offset.y = -30;
    }
    for (int w = 0; w < 2; w++) {
        int j = sewing(clock, w); if (j < 0) continue;
        const auto& f = festoons[j]; float age = clock - f.start; size_t b = size_t(8 + 7 * w);
        if (age >= .23f && age < kGarlandHung) tree.moving.push_back({ElfPieceKind::Garland, j, toM4(bones[b]), len(f.last - f.first), 0});
        bones[b].offset.y = -30;
    }
}

// Winter Postcards 2 (3D): lifelike walking & browsing Nativity Donkey (Cast model 31) strolling naturally across
// the open snow background behind the manger with 4-beat lateral-sequence equine locomotion, zero-slip IK hooves,
// grazing/sniffing pauses, attentive glances toward the crib, expressive ears, and tail swish!
Draw makeNativityDonkey(V center, float scale, float t) {
    Bind bj = beastBind(Beast::Donkey);
    auto toV = [](V3 u) -> V { return {u.x, u.y, u.z}; };
    const float dScale = 0.90f * scale;
    const float cycle = 32.0f;

    // Smooth curved strolling loop in the wide-open snow meadow behind the Nativity shelter & Magi
    // (z in [-2.35, -3.15]*scale, x in [-3.55, +2.48]*scale) — fully unobstructed on both left & right meadows,
    // well clear of shelter posts, Mary/Joseph/Magi, foreground photoTrees, and rear golden spruces.
    struct DPath { V p; float yaw; float speed; float graze; float lookManger; };
    auto evalPath = [&](float timeSec) -> DPath {
        float u = std::fmod(timeSec + cycle * 100.f, cycle);
        auto segPos = [&](float s, bool goingLeft) -> V {
            float x = goingLeft ? mix(2.48f, -3.55f, s) : mix(-3.55f, 2.48f, s);
            float zArch = goingLeft ? (-2.35f - .55f * std::sin(pi * s) - .18f * s)
                                    : (-2.53f - .62f * std::sin(pi * s) + .18f * s);
            return center + V{x * scale, 0.f, zArch * scale};
        };
        if (u < 3.0f) {
            // Calm start on right-rear meadow looking warmly toward the manger.
            float f = ease(u / 3.0f);
            float yaw = mix(-0.78f, -1.55f, ease((u - 1.8f) / 1.2f));
            return {segPos(0.f, true), yaw, 0.f, 0.f, 1.f - f * .5f};
        }
        if (u < 12.5f) {
            // Stroll left across behind the manger to the open left-rear meadow.
            float s = ease((u - 3.0f) / 9.5f);
            float s1 = ease(std::min(1.f, (u + .08f - 3.0f) / 9.5f));
            float s0 = ease(std::max(0.f, (u - .08f - 3.0f) / 9.5f));
            V p = segPos(s, true), d = segPos(s1, true) - segPos(s0, true);
            float spd = len(d) / .16f;
            float yaw = (spd > 1e-3f) ? std::atan2(d.x, d.z) : -1.55f;
            return {p, yaw, spd, 0.f, 0.f};
        }
        if (u < 18.5f) {
            // Pause in open left-rear snow meadow: brief curious graze/sniff then turn softly toward manger!
            float lu = u - 12.5f;
            float graze = ease(lu / 1.1f) * (1.f - ease((lu - 3.2f) / 1.1f));
            float yaw = mix(-1.42f, 0.92f, ease((lu - 3.6f) / 2.2f));
            return {segPos(1.f, true), yaw, 0.f, graze, 1.f - graze};
        }
        if (u < 28.5f) {
            // Stroll gracefully back across the snowy background meadow to the right-rear side!
            float s = ease((u - 18.5f) / 10.0f);
            float s1 = ease(std::min(1.f, (u + .08f - 18.5f) / 10.0f));
            float s0 = ease(std::max(0.f, (u - .08f - 18.5f) / 10.0f));
            V p = segPos(s, false), d = segPos(s1, false) - segPos(s0, false);
            float spd = len(d) / .16f;
            float yaw = (spd > 1e-3f) ? std::atan2(d.x, d.z) : 1.55f;
            return {p, yaw, spd, 0.f, 0.f};
        }
        // Settle calmly at right-rear meadow, turning softly to watch the manger.
        float lu = u - 28.5f;
        float yaw = mix(1.42f, -0.78f, ease(lu / 2.6f));
        return {segPos(1.f, false), yaw, 0.f, 0.f, ease(lu / 1.8f)};
    };

    const auto cur = evalPath(t);
    const float act = sat(cur.speed * 2.4f);
    const float period = 1.14f;
    const float beat = 2.f * pi * t / period;
    const float breath = std::sin(t * 1.45f);

    Draw d; d.group = Group::Cast; d.model = 31; d.scale = dScale; d.shadow = true;
    auto& p = d.pose; p.world = cur.p; p.yaw = cur.yaw;

    // Spine / barrel motion: subtle walk bob, lateral sway, grazing fore-dip, and calm breathing.
    V b0 = toV(bj[0]), b1 = toV(bj[1]), b2 = toV(bj[2]), b16 = toV(bj[16]);
    float bodyBob = act * .014f * std::cos(2.f * beat) + .006f * breath - cur.graze * .022f;
    float bodyRoll = act * .028f * std::sin(beat) + .006f * std::sin(t * .31f);
    float bodyPitch = act * .022f * std::cos(2.f * beat) + cur.graze * .045f + .008f * breath;
    Rot body = rx(bodyPitch) * rz(bodyRoll);
    p.bones[0] = attach(b0, b0 + V{act * .012f * std::sin(beat), bodyBob, 0.f}, body);

    // 4-beat lateral-sequence equine walk (LH -> LF -> RH -> RF) with world-locked zero-slip IK hooves!
    const float legPhase[4] = {0.25f, 0.75f, 0.00f, 0.50f}; // k=0 LF, 1 RF, 2 LH, 3 RH
    const Rot invCurYaw = ry(-cur.yaw);
    for (int k = 0; k < 4; ++k) {
        int a = 3 + k * 3;
        bool hind = k >= 2;
        float duty = hind ? .66f : .64f;
        float u = t / period - legPhase[k];
        u -= std::floor(u);
        float mid = t + (.5f * duty - u) * period;
        auto pa = evalPath(mid), pn = evalPath(mid + period);
        V jHip = toV(bj[a]), jKnee = toV(bj[a + 1]), jAnkle = toV(bj[a + 2]);
        V hoofLocal = jAnkle + V{0.f, -0.08f, 0.015f};
        // World-space planted hoof positions at current stance center and next stance center!
        V hoofA = pa.p + ry(pa.yaw)(hoofLocal * dScale);
        V hoofN = pn.p + ry(pn.yaw)(hoofLocal * dScale);
        float stepDist = len(hoofN - hoofA) / std::max(0.1f, dScale);
        float sw = sat((u - duty) / (1.f - duty));
        float arc = std::sin(pi * sw);
        float smooth = sw * sw * sw * (10.f + sw * (-15.f + 6.f * sw));
        float loft = arc * arc * std::min(.11f, .34f * stepDist);
        V hoofW = mix(hoofA, hoofN, smooth) + V{0.f, loft * dScale, 0.f};
        // Convert target hoof back into donkey's current local (unscaled) frame!
        V target = invCurYaw((hoofW - cur.p) * (1.f / dScale));
        // Clamp reach gently during sharp turns so hooves never over-extend.
        V root = p.bones[0](jHip);
        Rot shoe = rx(.28f * std::sin(2.f * pi * sw) * arc * arc * sat(stepDist / .18f));
        V ankle = target - shoe(hoofLocal - jAnkle);
        V line = ankle - root;
        float dist = std::max(1e-3f, len(line));
        float la = len(jKnee - jHip), lb = len(jAnkle - jKnee);
        float clamped = std::clamp(dist, std::fabs(la - lb) + 1e-3f, la + lb - 1e-3f);
        V axis = line * (1.f / dist);
        // Match beastBind(Beast::Donkey) curvature: fore knee bends slightly -z, hind stifle bends +z.
        V pole{0.f, 0.f, hind ? 1.f : -1.f};
        float along = (la * la - lb * lb + clamped * clamped) / (2.f * clamped);
        V perp = pole - axis * dot(pole, axis);
        float pLen = len(perp);
        V joint = root + axis * along + (pLen > 1e-4f ? perp * (1.f / pLen) : V{0, 0, 1}) * std::sqrt(std::max(0.f, la * la - along * along));
        V finalAnkle = root + axis * clamped;
        p.bones[a]     = attach(jHip, root, aim(jKnee - jHip, joint - root));
        p.bones[a + 1] = attach(jKnee, joint, aim(jAnkle - jKnee, finalAnkle - joint));
        p.bones[a + 2] = attach(jAnkle, finalAnkle, shoe);
    }

    // Neck & head: equine 2x-stride walk nod, sniffing/grazing dip, warm glance toward manger crib, ear tilt!
    V toManger = invCurYaw(center - cur.p);
    float mangerYaw = std::clamp(std::atan2(toManger.x, toManger.z), -.55f, .55f);
    float walkNod = act * .085f * std::cos(2.f * beat - .3f);
    float idleNod = (1.f - act) * (.07f * std::sin(t * .48f + .8f) + .04f * std::sin(t * 1.15f));
    float glance = cur.lookManger * mangerYaw * .75f + (1.f - cur.lookManger) * .16f * std::sin(t * .38f);
    float grazeNeck = cur.graze * (.72f + .06f * std::sin(t * 7.5f));
    float earTilt = .08f * std::sin(t * 2.1f) * std::pow(.5f + .5f * std::sin(t * .37f), 3.f);
    Rot neck = body * ry(glance * .45f) * rx(.06f + walkNod * .65f + idleNod * .55f + grazeNeck);
    p.bones[1] = attach(b1, p.bones[0](b1), neck);
    Rot head = neck * ry(glance * .55f) * rx(.04f + walkNod * .45f + idleNod * .45f + cur.graze * .22f) * rz(earTilt);
    p.bones[2] = attach(b2, p.bones[1](b2), head);
    p.bones[15] = p.bones[2];

    // Expressive tail swish (gentle walk swing + occasional flick).
    float tailSwish = act * .14f * std::sin(beat) + .24f * std::sin(t * 1.85f) * std::pow(.5f + .5f * std::sin(t * .41f + .5f), 3.f);
    p.bones[16] = attach(b16, p.bones[0](b16), body * ry(tailSwish) * rx(.08f * act + .06f * std::fabs(tailSwish)));
    return d;
}

// Winter Postcards 2 (3D): lifelike ovine locomotion, snow-pawing, grazing nibbles, vigilance scans, ear perks &
// tail flicks for the Nativity sheep (Cast model 13). Grounded in studies/r1/s12/sheep-study.md.
void animateLifelikeSheep(Draw& d, V baseStart, float scale, float clock) {
    const auto& j = town::joints[13];
    const float period = 0.92f;
    // Two calm, bounded lateral-sequence strolls separated by grazing, vigilance, and cud-chewing (stays inside open snow).
    auto travelAt = [](float x) {
        float c = std::clamp(x, 0.f, 34.f);
        auto leg = [&](float a, float b, float spd) {
            return spd * (rampIntegral(c - a, .56f) - rampIntegral(c - b, .56f));
        };
        return leg(.65f, 3.65f, .195f) + leg(28.4f, 31.3f, .165f);
    };
    const float yaw = -2.82f;
    const Rot turn = ry(yaw);
    const float travel = travelAt(clock);
    d.scale = scale;
    d.pose.world = baseStart + turn({travel * scale, 0.f, 0.f});
    d.pose.yaw = yaw;
    auto& b = d.pose.bones;

    // Velocity activation (0 when standing still, 1 during full walk).
    const float act = std::clamp((travelAt(clock + .035f) - travelAt(clock - .035f)) / .013f, 0.f, 1.f);
    const float beat = 2.f * pi * clock / period;
    const float breath = std::sin(clock * 2.02f); // calm ~19 breaths/min ovine respiratory cycle

    // Repeating 26 s grazing / vigilance / rumination behavioral cycle after initial arrival.
    const float cyc = std::fmod(clock, 26.0f);
    // Brief exploratory snow-paw with right foreleg (RF, k=3) right before the first graze (t = 4.1..5.3 s).
    float pawU = (clock >= 4.05f && clock <= 5.25f) ? (clock - 4.05f) / 1.20f : 0.f;
    float pawAmt = (pawU > 0.f && pawU < 1.f) ? std::sin(pi * pawU) : 0.f;
    // Active grazing envelope (smooth descent, steady nibble window, smooth lift).
    float graze = (curve(cyc, 5.45f, 6.85f) * (1.f - curve(cyc, 13.0f, 14.35f))) * (1.f - act);
    // Brief sniffing dip during the exploratory snow-paw.
    float sniff = pawAmt * .52f * (1.f - act);
    // Alert vigilance head-up scan right after grazing (t = 14.4..20.4 s in cycle).
    float alert = (curve(cyc, 14.3f, 15.2f) * (1.f - curve(cyc, 20.0f, 21.2f))) * (1.f - act);
    // Calm standing rumination / cud-chewing when neither walking nor grazing.
    float chew = (1.f - act) * (1.f - graze) * (1.f - sniff) * (.45f + .55f * (1.f - alert));

    // Spine / barrel motion (bone 0 pivoted at {0, 0.34, 0}): stride bob, lateral weight shift, subtle paw weight-shift & breathing.
    const V p0{0.f, .34f, 0.f};
    const float latShift = act * .0075f * std::sin(beat) - pawAmt * .014f; // shift slightly left (-z) when pawing RF
    const float vertBob = -.004f + act * .005f * std::cos(2.f * beat) + .0024f * breath - graze * .008f;
    const float bodyRoll = act * .019f * std::sin(beat) - pawAmt * .022f;
    const float bodyPitch = act * .015f * std::cos(2.f * beat) - graze * .032f + alert * .016f;
    b[0] = attach(p0, p0 + V{0.f, vertBob, latShift}, rx(bodyRoll) * rz(bodyPitch));

    // Four-beat lateral-sequence walk (LH -> LF -> RH -> RF) with world-locked zero-slip stance hooves!
    auto hoofBind = [&](int k) { return j[5 + 3 * k] + V{.013f, -.050f, 0.f}; };
    for (int k = 0; k < 4; ++k) {
        int f = 3 + k * 3;
        float duty = (k % 2) ? .635f : .665f;
        float u = clock / period - k * .25f;
        u -= std::floor(u);
        float mid = clock + (.5f * duty - u) * period;
        float a = travelAt(mid), next = travelAt(mid + period);
        float sw = sat((u - duty) / (1.f - duty));
        float arc = std::sin(pi * sw);
        float loft = arc * arc * std::min(.048f, .28f * (next - a));
        float smooth = sw * sw * sw * (10.f + sw * (-15.f + 6.f * sw));
        Rot shoe = rz(-.22f * std::sin(2.f * pi * sw) * arc * arc * sat((next - a) / .09f));
        V target = hoofBind(k) + V{mix(a, next, smooth) - travel, loft, 0.f};

        // Gentle right-foreleg exploratory snow pawing (k == 3) while the other 3 legs remain planted!
        if (k == 3 && pawAmt > .001f) {
            float reach = std::sin(pi * pawU);
            float scrape = std::sin(2.f * pi * pawU);
            float pawLift = (pawU < .55f) ? .052f * std::sin(pi * pawU / .55f) : .012f * std::sin(pi * (pawU - .55f) / .45f);
            target.x += .082f * reach;
            target.y += pawLift;
            shoe = rz(-.32f * std::max(0.f, scrape) - .14f * reach);
        }

        V ankle = target - shoe(hoofBind(k) - j[f + 2]);
        V root = b[0](j[f]);
        V line = ankle - root;
        float dist = std::max(1e-4f, len(line));
        V axis = line * (1.f / dist);
        V pole{(k % 2) ? 1.f : -1.f, 0.f, 0.f}; // front carpus bends forward (+x), hind hock points back (-x)
        float la = len(j[f + 1] - j[f]), lb = len(j[f + 2] - j[f + 1]);
        float clamped = std::clamp(dist, std::fabs(la - lb) + 1e-4f, la + lb - 1e-4f);
        float along = (la * la - lb * lb + clamped * clamped) / (2.f * clamped);
        V joint = root + axis * along + unit(pole - axis * dot(pole, axis)) * std::sqrt(std::max(0.f, la * la - along * along));
        b[f]     = attach(j[f], root, aim(j[f + 1] - j[f], joint - root));
        b[f + 1] = attach(j[f + 1], joint, aim(j[f + 2] - j[f + 1], ankle - joint));
        b[f + 2] = attach(j[f + 2], ankle, shoe);
    }

    // Grazing nibble-pluck micro-tugs (2.4 Hz) + slow lateral forage sweep + alert vigilance panoramic scan!
    float nibbleBurst = .5f + .5f * std::sin(clock * 1.15f);
    float nibble = graze * nibbleBurst * .075f * std::sin(clock * 15.1f);
    float forageSweep = graze * .24f * std::sin(clock * .85f + .6f);
    // Vigilance scan turns toward the Nativity crib (right/-z in local +x-forward -> positive/negative ry) and meadow.
    float vigScan = alert * (.38f * std::sin((cyc - 14.3f) * .95f) + .14f * std::cos((cyc - 14.3f) * 1.7f));
    float idleScan = (1.f - graze) * (1.f - alert) * .16f * std::sin(clock * .42f + .4f);
    float headYaw = forageSweep + vigScan + idleScan;

    // Walk locomotion head-bob (2x stride frequency counter-phase to forelimb strike) + rumination micro-nod!
    float walkBob = act * .065f * std::cos(2.f * beat - .35f);
    float cudChew = chew * .026f * std::sin(clock * 8.4f) * (.55f + .45f * std::sin(clock * .65f));
    float neckPitch = -1.52f * graze - .82f * sniff + .11f * alert - .08f * act + walkBob * .75f + nibble * .45f;
    float headPitch = -.74f * graze - .42f * sniff + .09f * alert + walkBob * .55f + nibble + cudChew + .025f * breath;
    float headRoll = .05f * std::sin(clock * .73f) * (1.f - act) + .04f * forageSweep;

    Rot neckR = ry(headYaw * .44f) * rz(neckPitch);
    b[1] = attach(j[1], b[0](j[1]), neckR);
    Rot headR = ry(headYaw) * rz(headPitch) * rx(headRoll);
    b[2] = attach(j[2], b[1](j[2]), headR);

    // Bone 15: articulated cupped leaf ears — perk up & swivel forward during alert scans, relax slightly during grazing,
    // with occasional crisp independent ovine ear flicks!
    float flick = std::pow(.5f + .5f * std::sin(clock * 1.63f + .9f), 14.f) * std::sin(clock * 22.f);
    float earPerk = .16f * alert - .10f * graze + .18f * flick;
    float earSwivel = .14f * alert * std::cos(clock * 1.4f) + .12f * flick;
    b[15] = attach(j[2], b[2](j[2]), headR * ry(earSwivel) * rz(earPerk));

    // Bone 16: articulated plump woolly tail — gentle walk sway + happy relaxed flicks while grazing/standing!
    const V tailRoot{-.255f, .395f, 0.f};
    float tailFlick = std::pow(.5f + .5f * std::sin(clock * .88f + 2.1f), 10.f) * std::sin(clock * 14.5f);
    float tailWag = act * .10f * std::sin(beat) + (.14f + .24f * graze) * tailFlick;
    float tailLift = .05f * act + .12f * std::fabs(tailFlick);
    b[16] = attach(tailRoot, b[0](tailRoot), rx(bodyRoll + tailWag) * rz(bodyPitch - tailLift));
}

// Winter Postcards 2 (3D): keep the Nativity sheep clear of Plate 4's foreground trees/shelter, drive it with our
// lifelike ovine locomotion & grazing controller, and add the background Donkey behind/right of the shelter.
void polishNativityCast(std::vector<Draw>& out, size_t first, float t) {
    // Locate the Nativity shelter (Cast model 12) to derive exact center and scale.
    V center{}; float scale = 0.f;
    for (size_t i = first; i < out.size(); i++) {
        if (out[i].group == Group::Cast && out[i].model == 12) { center = out[i].pose.world; scale = out[i].scale; break; }
    }
    if (scale <= 0.f) return;
    // Place the sheep (Cast model 13) in the wide-open foreground-right snow (clear of photoTree(1137, 568),
    // shelter posts, Mary, Joseph and the Magi, with all four hooves comfortably inside the bottom frame edge)
    // and animate with full lifelike ovine biomechanics!
    for (size_t i = first; i < out.size(); i++) {
        if (out[i].group == Group::Cast && out[i].model == 13) {
            V sheepStart = center + V{1.28f * scale, 0.f, 1.08f * scale};
            animateLifelikeSheep(out[i], sheepStart, 1.05f * scale, t);
            break;
        }
    }
    // Add the realistic Donkey strolling naturally across the open snow background behind the shelter & Magi.
    out.push_back(makeNativityDonkey(center, scale, t));
}

// Winter Postcards 2 (3D): layer playful snow-pounce hops, play-bow crouches, sibling glances and wagging tails
// onto the polar bear cubs (Wildlife model 1) while preserving stance ground contact and safe spacing.
void enrichPolarCubPlay(std::vector<Draw>& out, float t, uint32_t seed) {
    int sowIdx = -1;
    std::vector<int> cubIdx;
    for (int i = 0; i < int(out.size()); i++) {
        if (out[i].group != Group::Wildlife) continue;
        if (out[i].model == fauna::Sow) sowIdx = i;
        else if (out[i].model == fauna::Cub) cubIdx.push_back(i);
    }
    if (cubIdx.empty()) return;
    const auto& cj = fauna::rigs[fauna::Cub];
    for (size_t ci = 0; ci < cubIdx.size(); ci++) {
        auto& d = out[size_t(cubIdx[ci])];
        auto& p = d.pose;
        float ph = float(ci) * 3.7f + float((seed >> (ci * 5)) & 31u) * .19f;
        // Playful hop / snow-pounce every ~6.8 s (staggered between siblings).
        float cycle = std::fmod(t + ph, 6.8f);
        float crouch = ease(cycle / .32f) * (1.f - ease((cycle - .35f) / .22f));
        float hopU = std::clamp((cycle - .42f) / .52f, 0.f, 1.f);
        float hop = (cycle >= .42f && cycle <= .94f) ? std::sin(pi * hopU) : 0.f;
        float hopH = .15f * hop * hop;
        // Play-bow episode every ~9.2 s (forequarters dip down playfully, tail wags briskly, head looks up).
        float bowC = std::fmod(t + ph * 1.4f + 2.5f, 9.2f);
        float bow = ease((bowC - 1.0f) / .45f) * (1.f - ease((bowC - 2.35f) / .55f));
        // Look playfully toward sibling or Mom.
        V lookTarget{}; bool hasTarget = false;
        if (cubIdx.size() >= 2 && (int(t / 4.5f + ci) & 1) == 0) {
            lookTarget = out[size_t(cubIdx[1 - ci])].pose.world; hasTarget = true;
        } else if (sowIdx >= 0) {
            lookTarget = out[size_t(sowIdx)].pose.world; hasTarget = true;
        }
        float lookYaw = 0.f;
        if (hasTarget) {
            V toT = lookTarget - p.world;
            if (len(toT) > .25f) {
                float rel = std::remainder(std::atan2(toT.x, toT.z) - p.yaw, 2 * pi);
                lookYaw = std::clamp(rel, -.55f, .55f) * (.35f + .55f * std::max(bow, hop));
            }
        }
        // Apply hop elevation (only upwards, keeping stance feet at y = 0!) and playful body pitch/wiggle.
        p.world.y += hopH * d.scale;
        float pitch = .18f * bow - .16f * hop + .09f * crouch;
        float wiggle = .10f * std::sin(t * 7.5f + ph) * (bow + .35f);
        Rot extraBody = rx(pitch) * rz(wiggle);
        V b0 = p.bones[0](cj[0]);
        p.bones[0].r = p.bones[0].r * extraBody;
        p.bones[0].offset = b0 - p.bones[0].r(cj[0]) + V{0, -.055f * crouch - .04f * bow, 0};
        // Lively playful head tilt & glance toward sibling/Mom.
        Rot extraHead = ry(lookYaw) * rx(-.22f * bow - .10f * hop) * rz(.14f * std::sin(t * 3.8f + ph) * (.4f + bow));
        V b1 = p.bones[0](cj[1]);
        p.bones[1].r = p.bones[1].r * ry(lookYaw * .45f) * rx(-.10f * bow);
        p.bones[1].offset = b1 - p.bones[1].r(cj[1]);
        V b2 = p.bones[1](cj[2]);
        p.bones[2].r = p.bones[2].r * extraHead;
        p.bones[2].offset = b2 - p.bones[2].r(cj[2]);
        p.bones[15] = p.bones[2];
        // Brisk happy stubby tail wag!
        V b16 = p.bones[0](cj[16]);
        p.bones[16].r = p.bones[0].r * ry((.25f + .45f * std::max(bow, hop)) * std::sin(t * 11.f + ph));
        p.bones[16].offset = b16 - p.bones[16].r(cj[16]);
        // During a snow-pounce hop, tuck front paws playfully forward!
        if (hop > .05f) {
            for (int k = 0; k < 2; k++) {
                int i = 3 + k * 3;
                Rot tuck = rx(-.42f * hop);
                V sh = p.bones[0](cj[i]);
                p.bones[i].r = p.bones[i].r * tuck;
                p.bones[i].offset = sh - p.bones[i].r(cj[i]);
                V el = p.bones[i](cj[i + 1]);
                p.bones[i + 1].r = p.bones[i + 1].r * rx(-.35f * hop);
                p.bones[i + 1].offset = el - p.bones[i + 1].r(cj[i + 1]);
                V pw = p.bones[i + 1](cj[i + 2]);
                p.bones[i + 2].r = p.bones[i + 2].r * rx(.25f * hop);
                p.bones[i + 2].offset = pw - p.bones[i + 2].r(cj[i + 2]);
            }
        }
    }
}

// Winter Postcards 2 (3D): expressive Plate 4 snowman (Cast model 14) — slow head turn & tilt (bone 3),
// 9-piece coal mouth smiling randomly from a flat resting face (bones 4..10), and natural blinking eyelids (11..12).
void animateSnowmanFace(Draw& d, float t, uint32_t seed) {
    auto compose = [](const rink::Frame& a, const rink::Frame& b) -> rink::Frame {
        rink::Frame c;
        c.r = a.r * b.r;
        c.offset = a.r(b.offset) + a.offset;
        return c;
    };
    const float r0 = .42f, r1 = .31f, r2 = .22f;
    const float y0 = r0 * .85f, y1 = y0 + r0 * .8f + r1 * .75f, y2 = y1 + r1 * .8f + r2 * .8f;
    const V neckPivot{0, y1 + r1 * .78f, 0};
    // Slow, gentle organic head turn (yaw) and curious left/right tilt (roll/pitch).
    float ph = float(seed & 255u) * .11f;
    float headYaw   = .34f * std::sin(t * .31f + ph) * (.65f + .35f * std::cos(t * .13f + ph * .7f));
    float headTilt  = .16f * std::sin(t * .23f + ph * 1.4f + 1.1f);
    float headPitch = .07f * std::sin(t * .19f + ph * .9f);
    rink::Frame headF = attach(neckPivot, neckPivot, ry(headYaw) * rz(headTilt) * rx(headPitch));
    d.pose.bones[3] = headF;

    // Random smile from a flat face: resting mouth is flat (smile = 0); seeded stochastic windows lift outer/mid coals.
    const float smileWin = 10.5f;
    int sSlot = int(std::floor(std::max(0.f, t) / smileWin));
    uint32_t sh = shuffleKey(seed ^ uint32_t(sSlot + 1) * 0x51a71234u);
    float smile = 0.f, asym = 0.f;
    if ((sh % 100u) < 62u) {
        float start = sSlot * smileWin + 1.2f + hash01(sh ^ 1u) * 2.8f;
        float hold  = 2.8f + hash01(sh ^ 2u) * 2.6f;
        smile = ease((t - start) / .85f) * (1.f - ease((t - (start + hold)) / .95f));
        asym = (hash01(sh ^ 3u) - .5f) * .28f * smile;
    }
    for (int k = 4; k <= 10; k++) {
        float u = (k - 7) / 3.f; // -1..+1 across mouth bones
        float lift = smile * (.048f * u * u + .005f * (1.f - u * u)) + asym * u * .012f;
        rink::Frame mF; mF.offset = {0, lift, -std::fabs(u) * .004f * smile};
        d.pose.bones[size_t(k)] = compose(headF, mF);
    }

    // Randomized natural blinking (single & occasional double blinks), parented to head bone 3!
    const float blinkWin = 4.4f;
    int bSlot = int(std::floor(std::max(0.f, t) / blinkWin));
    uint32_t bh = shuffleKey(seed ^ uint32_t(bSlot + 1) * 0x7b1a92efu);
    float bStart = bSlot * blinkWin + 0.6f + hash01(bh ^ 1u) * 2.8f;
    auto blinkCurve = [](float dt) {
        return ease(dt / .075f) * (1.f - ease((dt - .095f) / .115f));
    };
    float closed = blinkCurve(t - bStart);
    if ((bh % 4u) == 0u) closed = std::max(closed, blinkCurve(t - (bStart + .28f)));
    // When open (closed == 0), eyelids tuck flat behind the eye surface (scale y -> 0.04, z -> 0.04); when closed -> 1.0!
    for (int k = 0; k < 2; k++) {
        float sd = k ? 1.f : -1.f;
        V ep{sd * r2 * .36f, y2 + r2 * .23f, r2 * .94f};
        Rot lidR;
        float sy = 0.04f + 0.96f * closed;
        lidR.x = {1, 0, 0}; lidR.y = {0, sy, 0}; lidR.z = {0, 0, 0.05f + 0.95f * closed};
        rink::Frame lidF = attach(ep, ep + V{0, (1.f - closed) * r2 * .12f, 0}, lidR);
        d.pose.bones[size_t(11 + k)] = compose(headF, lidF);
    }
}

// Winter Postcards 2 (3D): Lantern Village snowman building (Plate 31, Cast model 30) — snowballs remain 100% plain
// Winter Postcards 2 (3D): Snowman building overhaul (Item 6.2) — kids step up CLOSE and gently PLACE each
// decoration directly by hand (zero throwing!), place the Magic Top Hat VERY LAST (t = 52.4..55.0 s), and the
// moment the Magic Hat touches his head he magically awakens with a warm curved smile, blinking eyes & head motion!
void polishVillageSnowmanBuild(const Scene& s, std::vector<Draw>& out, size_t first) {
    if (s.story != Story::Village || s.plate != 31) return;
    float t = float(s.time);
    int snowIdx = -1, kidIdx[2] = {-1, -1};
    for (size_t i = first; i < out.size(); i++) {
        if (out[i].group != Group::Cast) continue;
        if (out[i].model == 30) snowIdx = int(i);
        else if (out[i].model == 0 && kidIdx[0] < 0) kidIdx[0] = int(i);
        else if (out[i].model == 1 && kidIdx[1] < 0) kidIdx[1] = int(i);
    }
    if (snowIdx < 0) return;
    auto& snow = out[size_t(snowIdx)];
    const V origin = snow.pose.world;
    const float sc = snow.scale;
    const V pins[3] = {{0, .39f, 0}, {0, .89f, 0}, {0, 1.32f, 0}};
    const float rad[3] = {.44f, .345f, .248f};
    const V hatRestPin = pins[2] + V{0, rad[2] * .92f, 0};
    // Decoration pin coordinates in snowman model space (matching actors.cpp case 30):
    // 6: garland, 7..9: 3 coal buttons, 10: carrot nose, 11: coal eyes, 12: flat resting coal mouth,
    // 13: joyful curved coal smile (awakened), 14: blinking snowy eyelids.
    const V decPin[7] = {
        pins[1] + V{0, .28f, .18f},
        pins[1] + V{0, .12f, rad[1] * .97f},
        pins[1] + V{0, .00f, rad[1] * .97f},
        pins[1] + V{0, -.12f, rad[1] * .97f},
        pins[2] + V{0, .00f, rad[2] * .95f},
        pins[2] + V{0, .06f, rad[2] * .92f},
        pins[2] + V{0, -.08f, rad[2] * .91f},
    };
    struct DecStep { int bone, kid; float t0, tSeat, tEnd; };
    // Every step: [t0..tSeat] child carries decoration locked in palm right onto snow surface;
    // [tSeat..tEnd] gentle press-and-hold while seated, then empty hand withdraws!
    static constexpr DecStep steps[7] = {
        { 6, 0, 40.8f, 42.3f, 42.9f}, // Kid 0 wraps green garland around neck
        { 7, 1, 42.7f, 43.7f, 44.1f}, // Kid 1 presses top coal button
        { 8, 1, 44.1f, 45.1f, 45.5f}, // Kid 1 presses middle coal button
        { 9, 1, 45.5f, 46.5f, 46.9f}, // Kid 1 presses bottom coal button
        {11, 0, 46.9f, 48.2f, 48.7f}, // Kid 0 places coal eyes
        {10, 1, 48.7f, 50.0f, 50.5f}, // Kid 1 presses carrot nose
        {12, 0, 50.5f, 51.8f, 52.3f}, // Kid 0 places resting coal mouth
    };
    constexpr float kHatStart = 52.4f, kHatSeat = 54.6f, kHatDone = 55.4f;

    // Hide all decorations & awakened face bones until placed / awakened!
    for (int b = 6; b <= 14; b++) snow.pose.bones[size_t(b)].offset.y = -30.f;
    // Override upstream's early top-hat placement: keep Magic Hat resting neatly on the snow beside Kid 0 until LAST!
    const V hatWaitLocal{-.58f, -.22f, .42f};
    if (t < kHatStart) {
        if (t < 24.5f) snow.pose.bones[3].offset.y = -30.f;
        else snow.pose.bones[3] = attach(hatRestPin, hatWaitLocal, rz(.16f));
    }

    auto worldToSnow = [&](V w) -> V { return (w - origin) * (1.f / sc); };
    V handWorld[2] = {origin + V{-.30f, .78f, .34f}, origin + V{.30f, .78f, .34f}};
    if (t >= 40.4f && t < 56.2f && kidIdx[0] >= 0 && kidIdx[1] >= 0) {
        float enter = ease((t - 40.4f) / .9f) * (1.f - ease((t - 55.4f) / .8f));
        for (int k = 0; k < 2; k++) {
            auto& kd = out[size_t(kidIdx[k])];
            V basePos = kd.pose.world;
            // Stand CLOSE to the snowman (0.37 m lateral, 0.44 m forward) so hands physically reach & press into snow!
            V targetPos = origin + V{k ? .37f : -.37f, 0.f, .44f};
            V curPos = mix(basePos, targetPos, enter);
            float faceYaw = std::atan2(origin.x - curPos.x, origin.z - curPos.z);
            float curYaw = kd.pose.yaw + std::remainder(faceYaw - kd.pose.yaw, 2 * pi) * enter;

            V reachW = origin + V{0, .95f * sc, .24f * sc};
            float reachAmt = 0.f;
            float tipToe = 0.f;
            // Check active decoration step for this child
            for (const auto& st : steps) {
                if (st.kid != k) continue;
                if (t >= st.t0 && t <= st.tEnd) {
                    if (t < st.tSeat) {
                        float u = (t - st.t0) / (st.tSeat - st.t0);
                        reachAmt = ease(u);
                    } else {
                        float w = (t - st.tSeat) / (st.tEnd - st.tSeat);
                        reachAmt = 1.f - ease((w - .30f) / .70f); // gentle press-and-hold, then smooth withdraw!
                    }
                    reachW = origin + decPin[st.bone - 6] * sc;
                    break;
                }
            }
            // Grand finale: Kid 0 picks up & places the Magic Top Hat LAST!
            if (k == 0 && t >= kHatStart && t <= kHatDone) {
                if (t < kHatSeat) {
                    float u = (t - kHatStart) / (kHatSeat - kHatStart);
                    V hatW = origin + hatRestPin * sc;
                    if (u < .35f) {
                        // Reach down to pick up the Magic Hat from the snow
                        float g = ease(u / .35f);
                        reachW = origin + hatWaitLocal * sc;
                        reachAmt = g;
                    } else {
                        // Sweep high & gently lower the Magic Hat straight down onto the snowman's head!
                        float lift = ease((u - .35f) / .65f);
                        float arcY = .16f * std::sin(pi * lift);
                        reachW = mix(origin + hatWaitLocal * sc, hatW + V{0, .06f * (1.f - lift), 0}, lift) + V{0, arcY, 0};
                        reachAmt = 1.f;
                        tipToe = .06f * lift;
                    }
                } else {
                    float w = (t - kHatSeat) / (kHatDone - kHatSeat);
                    reachW = origin + (hatRestPin + V{0, .05f * w, 0}) * sc;
                    reachAmt = 1.f - ease((w - .25f) / .75f);
                    tipToe = .06f * (1.f - ease(w));
                }
            }
            // Kid 1 claps & looks up excitedly while Kid 0 places the Magic Hat!
            float excited = (k == 1 && t >= kHatStart && t <= 56.2f) ? ease((t - kHatStart) / .6f) : 0.f;
            town::Rig r(unsigned(k), curPos + V{0, tipToe, 0}, curYaw, kd.scale);
            r.begin({.085f, 0, .02f}, {-.085f, 0, -.02f},
                    std::max(0.f, .04f + .05f * reachAmt - tipToe * .8f),
                    .08f + .14f * reachAmt,
                    (k ? -.05f : .05f) * reachAmt,
                    (k ? -.10f : .10f) * (1.f - .6f * reachAmt),
                    -.12f * reachAmt - .16f * tipToe - .12f * excited, 0.f, 0.f);
            int actHand = k ? 0 : 1; // inner hand closer to snowman
            V restAct = r.rest(actHand), restOth = r.rest(1 - actHand);
            V handGoal = mix(restAct, r.local(reachW), reachAmt * enter);
            if (excited > .01f) {
                float clap = .06f * std::sin(t * 9.f);
                handWorld[k] = r.palm(actHand, mix(restAct, V{.05f + clap, .82f, .24f}, excited));
                r.palm(1 - actHand, mix(restOth, V{-.05f - clap, .82f, .24f}, excited));
            } else {
                handWorld[k] = r.palm(actHand, handGoal);
                // When Kid 0 holds the Magic Hat high, bring both hands up to cradle it gently!
                if (k == 0 && t >= kHatStart + .6f && t <= kHatSeat + .2f) {
                    V othW = reachW + V{-.11f, -.02f, .03f};
                    r.palm(1 - actHand, mix(restOth, r.local(othW), reachAmt * enter));
                } else {
                    r.palm(1 - actHand, restOth);
                }
            }
            kd.pose = r.pose;
        }
    }
    // Decorations stay 100% locked inside the child's hand until seated — NEVER thrown through mid-air!
    for (const auto& st : steps) {
        if (t < st.t0) continue;
        int idx = st.bone - 6;
        if (t >= st.tSeat) {
            snow.pose.bones[size_t(st.bone)] = {}; // pressed cleanly onto snow surface!
        } else {
            V palmSnow = worldToSnow(handWorld[st.kid]);
            snow.pose.bones[size_t(st.bone)] = attach(decPin[idx], palmSnow, {});
        }
    }
    // Magic Top Hat placement LAST!
    if (t >= kHatStart && t < kHatSeat) {
        float u = (t - kHatStart) / (kHatSeat - kHatStart);
        if (u < .35f) {
            snow.pose.bones[3] = attach(hatRestPin, hatWaitLocal, rz(.16f));
        } else {
            float lift = ease((u - .35f) / .65f);
            V palmSnow = worldToSnow(handWorld[0]);
            snow.pose.bones[3] = attach(hatRestPin, palmSnow, rz(.16f * (1.f - lift)));
        }
    } else if (t >= kHatSeat) {
        snow.pose.bones[3] = {};
        // MAGICAL AWAKENING! The instant the Magic Hat lands (t >= kHatSeat), he comes to life:
        // flat mouth (bone 12) transforms into a warm joyful smile (bone 13), eyes blink happily (bone 14),
        // and his head turns & tilts warmly to watch the cheering children!
        float awake = ease((t - kHatSeat) / .75f);
        float age = t - kHatSeat;
        snow.pose.bones[12].offset.y = -30.f; // hide neutral mouth
        snow.pose.bones[13] = {};             // reveal joyful curved coal smile!
        float yaw = (.26f * std::sin(age * 1.15f) + .10f * std::sin(age * 2.3f)) * awake;
        float pitch = (-.08f + .06f * std::sin(age * 1.7f)) * awake;
        float roll = (.10f * std::sin(age * 1.45f + .6f)) * awake;
        Rot headR = ry(yaw) * rx(pitch) * rz(roll);
        V headPivot = pins[2] - V{0, rad[2] * .85f, 0};
        auto hf = attach(headPivot, headPivot, headR);
        // Apply joyful living head motion cohesively to head snowball, Magic Hat, carrot nose, eyes, smile & eyelids!
        for (int hb : {2, 3, 10, 11, 13}) snow.pose.bones[size_t(hb)] = hf;
        // Natural happy blinking via bone 14 (snowy eyelid hoods sweep down over coal eyes)
        float cyc = std::fmod(age + 1.2f, 3.6f);
        float blk = (cyc < .18f) ? std::sin(pi * cyc / .18f) : 0.f;
        auto lf = hf;
        lf.offset = lf.offset + headR({0, -.034f * blk, 0});
        snow.pose.bones[14] = lf;
        // Subtle happy wiggle of his stick arms once awake!
        for (int sd = 0; sd < 2; sd++) {
            float wave = (.12f * std::sin(age * 3.2f + sd * 1.7f)) * awake;
            V sh = pins[1] + V{(sd ? -1.f : 1.f) * rad[1] * .88f, .10f, 0};
            snow.pose.bones[size_t(4 + sd)] = attach(sh, sh, rz((sd ? -1.f : 1.f) * wave));
        }
    }
}

// Winter Postcards 2 (3D): Downtown Banff Avenue shoppers & animated swinging store doors (Plates 11 & 25) —
// bustling sidewalk crowd strolling, window-shopping, swinging real cedar-and-glass doors open, walking cleanly
// through the open recessed doorways into warm lit boutiques, and emerging carrying festive shopping bags & parcels!
void addTownShoppers(const Scene& s, std::vector<Draw>& out) {
    bool isP11 = (s.plate == 11 && (s.story == Story::Santa || s.story == Story::Lantern || s.story == Story::Gifts));
    bool isP25 = (s.plate == 25 && s.story == Story::Market);
    if (!isP11 && !isP25) return;

    const V vanish = s.cam.ground(611, std::max(s.cam.horizon + 8.f, 405.f));
    const float streetZ = vanish.z;
    const float crossZ = s.cam.ground(640, 591).z;
    const auto shops = banffAvenueLayout(crossZ);
    std::vector<float> doorOpen(shops.size(), 0.f);

    // Collect usable doorway shop indices per side (sorted front-to-back along Banff Avenue).
    std::vector<int> leftDoors, rightDoors;
    for (int i = 0; i < int(shops.size()); i++) {
        if (!shops[size_t(i)].hasDoor) continue;
        if (shops[size_t(i)].doorZ > -10.2f || shops[size_t(i)].doorZ < -46.f) continue;
        if (shops[size_t(i)].side < 0) leftDoors.push_back(i);
        else rightDoors.push_back(i);
    }

    // 10 distinct lively Banff Avenue shoppers on Plate 11 (4 on Plate 25): mix of door-entering shoppers and
    // festive sidewalk strollers/couples in disjoint Z zones across both sides of the avenue.
    struct ShopperSpec {
        unsigned model; float side; int doorSlot; float laneX; float spanZ; float scale; int carryKind;
        bool entersShop; float phaseBias;
    };
    const ShopperSpec specs[10] = {
        // Active shop-entering/exiting shoppers (aligned to exact Banff Avenue recessed doors!)
        {6, -1.f, 0, 5.90f, 5.8f, 0.98f, 32, true,  0.34f}, // Adult burgundy plaid -> left front shop door
        {0,  1.f, 0, 5.95f, 5.6f, 1.00f, 33, true,  0.60f}, // Child holly-red parka -> right front shop door
        {7, -1.f, 1, 6.05f, 6.2f, 0.97f, 34, true,  0.52f}, // Adult woman -> left 2nd shop door -> stacked parcels
        {6,  1.f, 1, 6.00f, 6.4f, 0.98f, 32, true,  0.36f}, // Adult shopper -> right 2nd shop door -> shopping bags
        {5, -1.f, 2, 5.95f, 6.5f, 0.98f, 33, true,  0.18f}, // Child evergreen coat -> left 3rd shop door
        {7,  1.f, 2, 6.05f, 6.5f, 0.97f, 34, true,  0.72f}, // Adult shopper -> right 3rd shop door -> parcels
        // Additional bustling Banff sidewalk strollers & window-shoppers (always visible along the street!)
        {1, -1.f, 0, 5.55f, 11.5f, 0.96f, 33, false, 0.12f}, // Child strolling left sidewalk with green bag
        {7,  1.f, 0, 5.55f, 12.0f, 0.98f, 32, false, 0.44f}, // Adult strolling right sidewalk with red/green bags
        {6, -1.f, 1, 5.60f, 13.0f, 0.99f, 34, false, 0.78f}, // Adult carrying stacked gifts down left avenue
        {5,  1.f, 1, 5.60f, 12.5f, 0.96f, 32, false, 0.25f}, // Child strolling right avenue with holiday bag
    };
    const int nShoppers = isP11 ? 10 : 4;
    const float t = float(s.time);

    for (int idx = 0; idx < nShoppers; idx++) {
        const auto& sp = specs[idx];
        const auto& sideDoors = (sp.side < 0.f) ? leftDoors : rightDoors;
        if (sideDoors.empty()) continue;
        int shopIdx = sideDoors[size_t(sp.doorSlot % int(sideDoors.size()))];
        const auto& sh = shops[size_t(shopIdx)];
        const float zDoor = sh.doorZ;

        uint32_t kh = shuffleKey(s.seed ^ uint32_t(idx + 1) * 0x4a7b2c1du);
        const float period = sp.entersShop ? (34.f + hash01(kh ^ 1u) * 10.f) : (28.f + hash01(kh ^ 1u) * 12.f);
        const float phaseOff = std::fmod(sp.phaseBias + hash01(kh ^ 2u) * .25f, 1.f) * period;
        const float ct = std::fmod(t + phaseOff, period);
        const float dirZ = ((idx & 1) ^ int((kh >> 4) & 1u)) ? 1.f : -1.f;
        const float zMin = std::max(-44.f, zDoor - sp.spanZ * .5f);
        const float zMax = std::min(-10.2f, zDoor + sp.spanZ * .5f);
        const float zStart = dirZ > 0 ? zMin : zMax;
        const float zEnd   = dirZ > 0 ? zMax : zMin;

        auto cxAt = [&](float z) { return vanish.x * (z / streetZ); };
        auto sidewalkX = [&](float z) { return sp.side * sp.laneX + cxAt(z); };
        // Inside the 0.88 m deep recessed vestibule (front wall at +-8.50, interior back wall at +-9.38).
        auto vestX     = [&](float z) { return sp.side * 9.02f + cxAt(z); };

        // Timeline segments within [0, period] for shop-entering shoppers:
        const float tPause0 = 4.2f + hash01(kh ^ 4u) * 1.4f, tPause1 = tPause0 + 2.0f;
        const float tDoorArr = 10.2f, tEnterEnd = 13.6f, tExitStart = 19.4f, tExitEnd = 22.8f;

        auto routeAt = [&](float at) -> town::Path {
            float u = std::fmod(at + phaseOff + period * 10.f, period);
            if (!sp.entersShop) {
                // Continuous organic sidewalk stroll with a relaxed boutique window-shopping pause!
                float half = period * .5f;
                bool outLeg = u < half;
                float lu = outLeg ? (u / half) : ((u - half) / half);
                float zA = outLeg ? zStart : zEnd, zB = outLeg ? zEnd : zStart;
                // Gentle mid-walk pause to admire a glowing Banff shop window.
                float moveU = lu < .36f ? (lu / .84f) : (lu < .52f ? (.36f / .84f) : ((lu - .16f) / .84f));
                float f = ease(sat(moveU));
                float z = mix(zA, zB, f);
                float x = sidewalkX(z) + .18f * std::sin(f * pi * 2.f + float(idx));
                float yaw = (zB > zA) ? 0.f : pi;
                if (lu >= .33f && lu <= .55f) {
                    float lookF = ease((lu - .33f) / .05f) * (1.f - ease((lu - .50f) / .05f));
                    float shopYaw = sp.side > 0 ? (pi * .5f) : (-pi * .5f);
                    yaw += std::remainder(shopYaw - yaw, 2 * pi) * lookF;
                }
                return {{x, 0, z}, yaw};
            }
            if (u < tDoorArr) {
                // Approach the exact recessed doorway along the Banff sidewalk with a window-shopping pause.
                float moveT = u < tPause0 ? u : (u < tPause1 ? tPause0 : u - (tPause1 - tPause0));
                float totalMove = tDoorArr - (tPause1 - tPause0);
                float f = ease(moveT / totalMove);
                float z = mix(zStart, zDoor, f);
                float x = sidewalkX(z) + .16f * std::sin(f * pi * 2.f + hash01(kh ^ 5u) * 6.f);
                float yaw = dirZ > 0 ? 0.f : pi;
                if (u >= tPause0 - .5f && u <= tPause1 + .5f) {
                    float lookF = ease((u - (tPause0 - .5f)) / .5f) * (1.f - ease((u - tPause1) / .5f));
                    float shopYaw = sp.side > 0 ? (pi * .5f) : (-pi * .5f);
                    yaw += std::remainder(shopYaw - yaw, 2 * pi) * lookF;
                }
                return {{x, 0, z}, yaw};
            }
            if (u < tEnterEnd) {
                // Walk straight through the open swinging cedar-and-glass doorway into the recessed vestibule!
                float f = ease((u - tDoorArr) / (tEnterEnd - tDoorArr));
                float x = mix(sidewalkX(zDoor), vestX(zDoor), f);
                return {{x, 0, zDoor}, sp.side > 0 ? (pi * .5f) : (-pi * .5f)};
            }
            if (u < tExitStart) {
                return {{vestX(zDoor), 0, zDoor}, sp.side > 0 ? (-pi * .5f) : (pi * .5f)};
            }
            if (u < tExitEnd) {
                // Step back out through the open doorway onto the snowy sidewalk holding holiday bags/packages!
                float f = ease((u - tExitStart) / (tExitEnd - tExitStart));
                float x = mix(vestX(zDoor), sidewalkX(zDoor), f);
                return {{x, 0, zDoor}, sp.side > 0 ? (-pi * .5f) : (pi * .5f)};
            }
            // Stroll away along Banff Avenue carrying festive purchases.
            float f = ease((u - tExitEnd) / (period - tExitEnd));
            float z = mix(zDoor, zEnd, f);
            float x = sidewalkX(z) + .18f * std::sin(f * pi * 2.f + 1.3f);
            float yaw = dirZ > 0 ? 0.f : pi;
            return {{x, 0, z}, yaw};
        };

        // Drive this exact shop's swinging door angle smoothly open as the shopper enters or exits!
        if (sp.entersShop) {
            float openIn  = ease((ct - (tDoorArr + .35f)) / .85f) * (1.f - ease((ct - (tEnterEnd + .15f)) / .85f));
            float openOut = ease((ct - (tExitStart - .55f)) / .75f) * (1.f - ease((ct - (tExitEnd - .15f)) / .90f));
            doorOpen[size_t(shopIdx)] = std::max(doorOpen[size_t(shopIdx)], std::max(openIn, openOut));
        }

        // Fade cleanly ONLY once physically inside the warm recessed doorway vestibule (past x = +-8.70 m)!
        float opacity = 1.f;
        if (sp.entersShop && ct >= tEnterEnd - .50f && ct <= tExitStart + .50f) {
            if (ct < tEnterEnd) opacity = 1.f - ease((ct - (tEnterEnd - .50f)) / .50f);
            else if (ct > tExitStart) opacity = ease((ct - tExitStart) / .50f);
            else opacity = 0.f;
        }
        if (opacity <= 0.01f) continue;

        bool carrying = sp.entersShop ? (ct >= tExitStart) : true;
        unsigned rigId = sp.model;
        auto cur = routeAt(t);
        town::Rig r(rigId, cur.p, cur.yaw, sp.scale);
        auto gait = town::walkStyle(rigId, s.seed ^ uint32_t(idx * 97), carrying);
        float spd = sat(len(routeAt(t + .05f).p - routeAt(t - .05f).p) * 10.f);
        float beat = gait.beat(t, spd), arm = gait.arm * beat, sway = gait.sway * beat;
        r.begin(r.local(town::walkSole(routeAt, t, 0, gait, .096f * sp.scale)),
                r.local(town::walkSole(routeAt, t, 1, gait, .096f * sp.scale)),
                .032f, .062f, .052f * sway, .08f * std::sin(t * .7f + idx) - .07f * sway,
                .018f * std::sin(t * .65f + idx), .62f * sway, spd);
        V leftHandW{}, rightHandW{};
        if (carrying && sp.carryKind == 34) {
            V boxLocal{0, r.shoulder(0).y - .30f, .27f};
            leftHandW = r.palm(0, boxLocal + V{.12f, 0, 0});
            rightHandW = r.palm(1, boxLocal + V{-.12f, 0, 0});
            V boxW = (leftHandW + rightHandW) * .5f - V{0, .06f, 0};
            auto& pkg = town::prop(out, 34, boxW, sp.scale, cur.yaw);
            pkg.opacity = opacity;
        } else if (carrying) {
            leftHandW = r.palm(0, r.walkHand(0, arm * .45f) + V{.04f, -.04f, .02f});
            rightHandW = r.palm(1, r.walkHand(1, arm * .55f) + V{-.04f, -.03f, .02f});
            auto& bag1 = town::prop(out, unsigned(sp.carryKind), leftHandW, sp.scale, cur.yaw);
            bag1.opacity = opacity;
            if ((kh & 1u) == 0u) {
                auto& bag2 = town::prop(out, sp.carryKind == 32 ? 33u : 32u, rightHandW, sp.scale * .92f, cur.yaw);
                bag2.opacity = opacity;
            }
        } else {
            r.palm(0, r.walkHand(0, arm));
            r.palm(1, r.walkHand(1, arm));
        }
        Draw d;
        d.group = Group::Cast;
        d.model = sp.model;
        d.pose = r.pose;
        d.scale = sp.scale;
        d.opacity = opacity;
        out.push_back(d);
    }

    // Emit the hinged Banff Avenue storefront doors (Cast 54) in EVERY visible shop doorway along both sides!
    for (size_t i = 0; i < shops.size(); i++) {
        const auto& sh = shops[i];
        if (!sh.hasDoor || sh.doorZ < -68.f) continue;
        const float cx = vanish.x * (sh.doorZ / streetZ);
        // Hinge sits 0.16 m recessed inside the stone/timber jamb on the upstream side of the 1.04 m door opening.
        const float hingeX = float(sh.side) * (8.50f + 0.16f) + cx;
        const float hingeZ = sh.doorZ - float(sh.side) * 0.52f;
        const float openRad = doorOpen[i] * 1.32f; // swings up to 76 deg cleanly inward into the 0.88 m vestibule!
        const float doorYaw = -float(sh.side) * (pi * .5f) + openRad;
        town::prop(out, 54, {hingeX, 0.f, hingeZ}, 1.0f, doorYaw);
    }
}

// Winter Postcards 2 (3D): livelier, more playful upper-body & head energy for the snowball-fighting kids (Cast 0/1)
// while keeping stance boots planted and throwing hands locked on the snowball.
void enrichSnowballPlay(const Scene& s, std::vector<Draw>& out) {
    bool fight = (s.story == Story::Snowballs) || (s.story == Story::Village && s.plate == 31 && s.time >= 55.0);
    if (!fight) return;
    float t = float(s.time);
    for (auto& d : out) {
        if (d.group != Group::Cast || (d.model != 0 && d.model != 1)) continue;
        float ph = d.model ? 2.15f : 0.45f;
        const auto& j = town::joints[d.model];
        // Playful excited ready-bounce, cheeky head tilts, and lively celebration sway.
        float cheer = std::pow(.5f + .5f * std::sin(t * 1.45f + ph), 5.f);
        float wiggle = .09f * std::sin(t * 5.2f + ph) * (.35f + .65f * cheer);
        float headBob = .12f * std::sin(t * 3.4f + ph) * (.4f + .6f * cheer);
        V chP = d.pose.bones[CHEST](j[CHEST]);
        Rot chR = rz(wiggle) * rx(-.04f * cheer);
        d.pose.bones[CHEST].r = d.pose.bones[CHEST].r * chR;
        d.pose.bones[CHEST].offset = chP - d.pose.bones[CHEST].r(j[CHEST]);
        V hdP = d.pose.bones[HEAD](j[HEAD]);
        d.pose.bones[HEAD].r = d.pose.bones[HEAD].r * rz(headBob) * ry(.14f * std::sin(t * 2.1f + ph));
        d.pose.bones[HEAD].offset = hdP - d.pose.bones[HEAD].r(j[HEAD]);
    }
}

// Winter Postcards 2 (3D): Downhill Skiing choreography (Plate 32, Story::SkiHill) — 4 skiers (3 adults + 1 child)
// carving parallel S-turns down the sloped alpine terrain (skiSlopeY) with flexed skiing posture, turn angulation,
// pole plants, and carving snow-spray roost particles!
void performSkiHill(const Scene& s, std::vector<Draw>& out) {
    struct SkierSpec { unsigned model; unsigned rigId; float zBase; float speed; float amp; float freq; float phase; float scale; };
    const SkierSpec skiers[4] = {
        {36, 6, -13.5f, 3.85f, 1.45f, 0.36f, 0.00f, 1.00f}, // Adult M (red alpine shell, foreground piste)
        {37, 7, -16.8f, 3.45f, 1.60f, 0.34f, 0.32f, 0.98f}, // Adult W (royal blue parka, mid piste)
        {38, 0, -11.4f, 3.20f, 1.15f, 0.44f, 0.61f, 0.96f}, // Child (spruce green ski jacket, near lane)
        {37, 7, -19.8f, 4.10f, 1.35f, 0.32f, 0.84f, 0.95f}, // Fast skier (upper piste)
    };
    const float t = float(s.time);
    for (int k = 0; k < 4; k++) {
        const auto& sk = skiers[k];
        uint32_t kh = shuffleKey(s.seed ^ uint32_t(k + 1) * 0x51a7beefu);
        const float span = 44.f;
        const float period = span / sk.speed;
        const float u = std::fmod(t / period + sk.phase + hash01(kh) * .25f, 1.f);
        const float x = mix(-21.f, 23.f, u);
        const float ph = x * sk.freq + float(k) * 1.35f;
        const float carve = sk.amp * std::sin(ph);
        const float dCarveDx = sk.amp * sk.freq * std::cos(ph);
        const float curv = -sk.amp * sk.freq * sk.freq * std::sin(ph); // >0 turning left, <0 turning right
        const float z = sk.zBase - 0.28f * x + carve;
        const float y = skiSlopeY(x, z);
        // Tangent heading along the downhill S-turn + slope pitch!
        const float dzDx = -0.28f + dCarveDx;
        const float yaw = std::atan2(1.f, dzDx);
        const float dY = (skiSlopeY(x + .4f, z + dzDx * .4f) - skiSlopeY(x - .4f, z - dzDx * .4f)) / std::hypot(.8f, dzDx * .8f);
        const float slopePitch = std::atan(dY); // negative going downhill
        const float bank = clamp(curv * 1.45f, -.42f, .42f); // carve lean into turn!

        // Build athletic flexed downhill skiing posture on the matching human bind.
        town::Rig r(sk.rigId, {x, y, z}, yaw, sk.scale);
        float crouch = 0.24f + 0.08f * std::fabs(std::sin(ph));
        float leanFwd = 0.34f + 0.12f * std::fabs(std::sin(ph)) - slopePitch * 0.65f;
        float counter = -bank * 0.55f; // shoulders counter-face down the fall line!
        r.begin({.125f, .02f, .04f * std::sin(ph)}, {-.125f, .02f, -.04f * std::sin(ph)},
                crouch, leanFwd, bank * .35f, counter, -.16f, counter, 0.f);
        // Pitch both ski-attached ankles smoothly along the downhill terrain slope!
        const auto& bj = town::joints[sk.rigId];
        for (int side = 0; side < 2; side++) {
            int an = side ? RANKLE : LANKLE;
            V ap = r.pose.bones[an](bj[an]);
            r.pose.bones[an].r = r.pose.bones[an].r * rx(-slopePitch * 0.85f) * rz(bank * 0.55f);
            r.pose.bones[an].offset = ap - r.pose.bones[an].r(bj[an]);
        }
        // Athletic ski-pole forward hold with rhythmic pole-plant dip entering each carve!
        float plantL = std::max(0.f, std::cos(ph)) * .12f;
        float plantR = std::max(0.f, -std::cos(ph)) * .12f;
        r.palm(0, r.shoulder(0) + V{ .18f, -.22f - plantL, .32f + plantL * .5f});
        r.palm(1, r.shoulder(1) + V{-.18f, -.22f - plantR, .32f + plantR * .5f});
        Draw d; d.group = Group::Cast; d.model = sk.model; d.pose = r.pose; d.scale = sk.scale;
        out.push_back(d);

        // Animated 7-bone fluttering knitted skier scarf streaming behind collar in downhill slipstream (Item 7.3)!
        {
            V neckLocal = r.pose.bones[HEAD](bj[HEAD]) + r.pose.bones[CHEST].r({0, -.08f, -.04f});
            V neckW = r.pose.world + ry(yaw)(neckLocal * sk.scale);
            Draw scarf; scarf.group = Group::Cast; scarf.model = 55u + unsigned(k); scarf.scale = sk.scale;
            scarf.pose.world = neckW; scarf.pose.yaw = yaw;
            const float segL = .145f;
            V pos{0, 0, 0};
            for (int b = 0; b < 7; b++) {
                float su = float(b) / 6.f;
                // Multi-frequency travelling cloth wave + lateral centrifugal whip opposite carved S-turn!
                float waveY = (.14f + .36f * su) * std::sin(t * (10.5f + k * 1.1f) - b * .92f + k * 2.1f);
                float waveX = (.12f + .32f * su) * std::cos(t * (8.2f + k * .9f) - b * .85f + k * 1.3f) - bank * (1.15f * su);
                float liftPitch = .16f - slopePitch * .45f + waveY;
                Rot segR = ry(waveX) * rx(liftPitch) * rz(waveX * .55f);
                scarf.pose.bones[size_t(b)] = attach({0, 0, 0}, pos, segR);
                pos = pos + segR({0, 0, -segL});
            }
            out.push_back(scarf);
        }

        // Emit crisp snow-spray powder roost off the outside carving ski edge on hard turns!
        if (std::fabs(curv) > 0.12f && x > -16.f && x < 18.f) {
            Draw puff; puff.group = Group::Cast; puff.model = 18; puff.shadow = false;
            float sideSign = curv > 0 ? -1.f : 1.f;
            puff.pose.world = {x - .25f, y + .08f, z + sideSign * .22f};
            puff.scale = 0.75f + 0.55f * std::min(1.f, std::fabs(curv) * 2.5f);
            puff.opacity = 0.82f;
            out.push_back(puff);
        }
    }

    // Wind-flapping animated cloth slalom ski flags pinned to all 14 gate poles (Item 7.3)!
    for (int g = 0; g < 7; g++) {
        float gx = -15.f + g * 5.0f;
        for (int side = 0; side < 2; side++) {
            float gz = (side ? -9.5f : -21.5f) - 0.28f * gx;
            float gy = skiSlopeY(gx, gz);
            Draw fl; fl.group = Group::Cast; fl.model = ((g + side) & 1) ? 59u : 60u; fl.scale = 1.0f;
            fl.pose.world = {gx, gy + 1.58f, gz};
            float ph0 = float(g) * 1.37f + float(side) * 2.61f;
            float gust = .72f + .38f * std::sin(t * 1.25f + ph0 * .4f) + .18f * std::sin(t * 2.9f + ph0);
            fl.pose.yaw = .18f + .16f * std::sin(t * .85f + ph0); // mountain breeze blowing down-valley (+x/+z)
            const float segW = .115f;
            V pos{0, 0, 0};
            for (int b = 0; b < 6; b++) {
                float u = float(b) / 5.f;
                float flap = (.12f + .44f * u * u) * gust * std::sin(t * (9.2f + .4f * (g % 3)) - b * .95f + ph0);
                float flutter = .09f * u * std::cos(t * 14.5f - b * 1.35f + ph0);
                Rot segR = ry(flap) * rx(flutter);
                fl.pose.bones[size_t(b)] = attach({0, 0, 0}, pos, segR);
                pos = pos + segR({segW, 0, 0});
            }
            out.push_back(fl);
        }
    }
}

// Winter Postcards 2 (3D): Santa's Workshop choreography (Plate 33, Story::Workshop) — Elves physically picking up
// discrete wooden toy parts from their workbenches, carrying them in hand, assembling & hammering a wooden steam train
// (left bench) and assembling & painting a wooden rocking horse (right bench), wrapping gifts (back bench), plus Santa!
void performWorkshop(const Scene& s, std::vector<Draw>& out) {
    const float t = float(s.time);
    // Static completed displays: Nutcracker standing proudly on right bench corner, wrapped gifts on back bench, Santa's sack!
    town::prop(out, 41, { 2.66f, .795f, -5.94f}, 0.94f, -.28f); // Painted nutcracker on right bench corner
    town::prop(out, 34, { 0.12f, .795f, -8.32f}, 1.00f,  .12f); // Wrapped presents on back bench
    town::prop(out, 43, { 3.55f, .00f,  -4.65f}, 1.12f, -.35f); // Santa's overflowing red velvet toy sack

    // Helper: build an animated Workshop Elf (models 0, 1, 3) on Cast child/elf-scale rig (uses elfBinds()[0/1] exact match!).
    auto makeElf = [&](unsigned wModel, V pos, float yaw, float scale, float lean, float torsoYaw, float headYaw, float headPitch,
                       V lHandLocal, V rHandLocal, float walkPhase, float walkAmt, V* outRightHandW = nullptr, V* outLeftHandW = nullptr) {
        const auto& j = elfBinds()[wModel == 1 ? 1 : 0];
        Draw d; d.group = Group::Workshop; d.model = wModel; d.scale = scale; d.shadow = true;
        auto& p = d.pose; p.world = pos; p.yaw = yaw;
        float bob = .018f * std::fabs(std::sin(walkPhase)) * walkAmt;
        float sway = .045f * std::sin(walkPhase) * walkAmt;
        Rot pelvR = ry(torsoYaw * .35f) * rx(lean * .35f) * rz(sway * .5f);
        p.bones[PELVIS] = attach(j[PELVIS], j[PELVIS] + V{0, -bob, 0}, pelvR);
        Rot chR = pelvR * ry(torsoYaw * .65f) * rx(lean * .65f) * rz(-sway * 1.2f);
        p.bones[CHEST] = attach(j[CHEST], p.bones[PELVIS](j[CHEST]), chR);
        Rot hdR = chR * ry(headYaw) * rx(headPitch);
        p.bones[HEAD] = attach(j[HEAD], p.bones[CHEST](j[HEAD]), hdR);
        p.bones[HAIRA] = p.bones[HEAD]; p.bones[HAIRB] = p.bones[HEAD];
        // Legs: planted or stepping cleanly!
        for (int sd = 0; sd < 2; sd++) {
            int hp = sd ? RHIP : LHIP, kn = sd ? RKNEE : LKNEE, an = sd ? RANKLE : LANKLE;
            float ph = walkPhase + (sd ? pi : 0.f);
            float swing = std::sin(ph) * walkAmt;
            float lift = std::max(0.f, std::cos(ph)) * .07f * walkAmt;
            V root = p.bones[PELVIS](j[hp]);
            V target = j[an] + V{0, lift, swing * .18f};
            V line = target - root; float L = std::max(.05f, len(line));
            float la = len(j[kn] - j[hp]), lb = len(j[an] - j[kn]);
            float along = std::clamp((la * la - lb * lb + L * L) / (2.f * L), 0.f, la * .99f);
            V axis = unit(line), pole{0, 0, 1};
            V knee = root + axis * along + unit(pole - axis * dot(pole, axis)) * std::sqrt(std::max(0.f, la * la - along * along));
            p.bones[hp] = attach(j[hp], root, aim(j[kn] - j[hp], knee - root));
            p.bones[kn] = attach(j[kn], knee, aim(j[an] - j[kn], target - knee));
            p.bones[an] = attach(j[an], target, {});
        }
        // Arms via exact 2-bone IK to lHandLocal / rHandLocal!
        for (int sd = 0; sd < 2; sd++) {
            int sh = sd ? RSHOULDER : LSHOULDER, el = sd ? RELBOW : LELBOW, wr = sd ? RWRIST : LWRIST;
            V root = p.bones[CHEST](j[sh]);
            V tgt = sd ? rHandLocal : lHandLocal;
            V line = tgt - root; float la = len(j[el] - j[sh]), lb = len(j[wr] - j[el]);
            float maxR = (la + lb) * .99f, L = std::clamp(len(line), .05f, maxR);
            V axis = unit(line);
            float along = std::clamp((la * la - lb * lb + L * L) / (2.f * L), -la * .98f, la * .98f);
            V pole{sd ? -.55f : .55f, -.32f, -.65f};
            V elbow = root + axis * along + unit(pole - axis * dot(pole, axis)) * std::sqrt(std::max(0.f, la * la - along * along));
            V end = root + axis * L;
            p.bones[sh] = attach(j[sh], root, aim(j[el] - j[sh], elbow - root));
            p.bones[el] = attach(j[el], elbow, aim(j[wr] - j[el], end - elbow));
            p.bones[wr] = attach(j[wr], end, p.bones[el].r);
            if (sd == 1 && outRightHandW) *outRightHandW = pos + ry(yaw)(end * scale);
            if (sd == 0 && outLeftHandW)  *outLeftHandW  = pos + ry(yaw)(end * scale);
        }
        out.push_back(d);
    };

    // Helper: pick-lift-carry-place arc for a discrete toy part in bench local space (returns world position + carry flag).
    auto partMotion = [](V fromP, V toP, float u, float liftH) -> V {
        // u in [0, 1]: 0..0.22 lift, 0.22..0.78 carry arc, 0.78..1.0 lower cleanly into place!
        float f = ease(u);
        V p = mix(fromP, toP, f);
        p.y += liftH * std::sin(pi * sat(u));
        return p;
    };

    // Shared 24-second synchronized workshop master cycle (Item 6.1):
    //   - Elf 0 (Left Bench) assembles the wooden steam train WHEELS FIRST in ct0 in [0..17.6), pauses proudly
    //     while Elf 2 collects the completed train in ct0 in [17.6..23.2), then fresh parts appear!
    //   - Elf 1 (Right Bench) builds & paints the rocking horse on a +12 s offset cycle (ct1 = fmod(ct0 + 12, 24)),
    //     so Elf 2 seamlessly collects the completed rocking horse in ct0 in [5.6..11.2) using ONLY open floor aisles!
    const float masterPeriod = 24.0f;
    const float ct0 = std::fmod(t + 4.8f, masterPeriod);
    const float ct1 = std::fmod(ct0 + 12.0f, masterPeriod);

    // Helper: collision-free open-floor polyline path sampler (strictly avoids all 3 workbenches!).
    auto samplePolyline = [](const std::vector<V>& pts, float u, float& outYaw) -> V {
        u = sat(u);
        std::vector<float> cum(pts.size(), 0.f);
        for (size_t i = 1; i < pts.size(); i++) cum[i] = cum[i - 1] + len(pts[i] - pts[i - 1]);
        float total = std::max(1e-4f, cum.back());
        float d = u * total;
        for (size_t i = 1; i < pts.size(); i++) {
            if (d <= cum[i] || i + 1 == pts.size()) {
                float seg = std::max(1e-4f, cum[i] - cum[i - 1]);
                float f = sat((d - cum[i - 1]) / seg);
                V dir = pts[i] - pts[i - 1];
                outYaw = std::atan2(dir.x, dir.z);
                return mix(pts[i - 1], pts[i], f);
            }
        }
        outYaw = 0.f; return pts.back();
    };

    // Compute Elf 2 (Toy Collector & Gift Runner) position, yaw & what she is carrying right now!
    // Open floor corridors:
    //   backBench = {0.15, 0, -7.55} -> centerAisle = {0.15, 0, -4.55} -> frontRight = {1.95, 0, -5.05}
    //   frontLeft = {-2.05, 0, -5.05} -> sackDrop = {3.15, 0, -4.75} (all >= 0.50 m clear of every table!).
    V elf2Pos{0.15f, 0, -4.55f};
    float elf2Yaw = 0.f;
    bool elf2Moving = false;
    int elf2CarryKind = 0; // 0 = empty, 1 = gift box, 2 = completed rocking horse, 3 = completed wooden train
    float elf2CarryYaw = 0.f;
    V elf2CarryPos{};
    {
        const V pBack{0.15f, 0, -7.55f}, pMid{0.15f, 0, -4.55f};
        const V pRightFront{1.95f, 0, -5.05f}, pRightAisle{1.95f, 0, -4.55f};
        const V pLeftFront{-2.05f, 0, -5.05f}, pLeftAisle{-2.05f, 0, -4.55f};
        const V pSack{3.10f, 0, -4.75f};

        if (ct0 < 5.6f) {
            // Segment A [0.0..5.6): Pick up wrapped gift at back bench -> walk down center aisle -> drop at Santa's sack -> head to right bench front!
            if (ct0 < 1.2f) {
                elf2Pos = pBack; elf2Yaw = pi; elf2CarryKind = (ct0 > .5f) ? 1 : 0;
            } else if (ct0 < 4.2f) {
                elf2Pos = samplePolyline({pBack, pMid, pSack}, ease((ct0 - 1.2f) / 3.0f), elf2Yaw);
                elf2Moving = true; elf2CarryKind = 1;
            } else {
                elf2Pos = samplePolyline({pSack, pRightAisle, pRightFront}, ease((ct0 - 4.2f) / 1.4f), elf2Yaw);
                elf2Moving = true; elf2CarryKind = 0;
            }
        } else if (ct0 < 11.6f) {
            // Segment B [5.6..11.6): Collect FINISHED Rocking Horse from front of right bench -> carry along front aisle to Santa's sack!
            if (ct0 < 6.8f) {
                elf2Pos = pRightFront; elf2Yaw = pi - .18f; elf2Moving = false;
                elf2CarryKind = (ct0 >= 6.2f) ? 2 : 0;
            } else if (ct0 < 10.6f) {
                elf2Pos = samplePolyline({pRightFront, pRightAisle, pSack}, ease((ct0 - 6.8f) / 3.8f), elf2Yaw);
                elf2Moving = true; elf2CarryKind = 2;
            } else {
                elf2Pos = pSack; elf2Yaw = pi * .35f; elf2Moving = false; elf2CarryKind = 0;
            }
        } else if (ct0 < 17.6f) {
            // Segment C [11.6..17.6): Walk cleanly along open front corridor across workshop to front of left bench!
            if (ct0 < 16.4f) {
                elf2Pos = samplePolyline({pSack, pMid, pLeftAisle, pLeftFront}, ease((ct0 - 11.6f) / 4.8f), elf2Yaw);
                elf2Moving = true; elf2CarryKind = 0;
            } else {
                elf2Pos = pLeftFront; elf2Yaw = pi + .18f; elf2Moving = false; elf2CarryKind = 0;
            }
        } else {
            // Segment D [17.6..24.0): Collect FINISHED Wooden Train from front of left bench -> carry along open front aisle to Santa's sack -> return to back bench!
            if (ct0 < 18.4f) {
                elf2Pos = pLeftFront; elf2Yaw = pi + .18f; elf2Moving = false;
                elf2CarryKind = (ct0 >= 18.0f) ? 3 : 0;
            } else if (ct0 < 22.4f) {
                elf2Pos = samplePolyline({pLeftFront, pLeftAisle, pMid, pSack}, ease((ct0 - 18.4f) / 4.0f), elf2Yaw);
                elf2Moving = true; elf2CarryKind = 3;
            } else {
                elf2Pos = samplePolyline({pSack, pMid, pBack}, ease((ct0 - 22.4f) / 1.6f), elf2Yaw);
                elf2Moving = true; elf2CarryKind = 0;
            }
        }
        bool carrying = (elf2CarryKind != 0);
        V lH = carrying ? V{ .15f, .70f, .26f} : V{ .18f, .52f, .12f * std::sin(t * 7.f)};
        V rH = carrying ? V{-.15f, .70f, .26f} : V{-.18f, .52f, -.12f * std::sin(t * 7.f)};
        makeElf(3, elf2Pos, elf2Yaw, 1.00f, .06f, 0.f, .10f * std::sin(t * 1.5f), .04f, lH, rH, t * 7.6f, elf2Moving ? 1.f : 0.f);
        elf2CarryPos = elf2Pos + ry(elf2Yaw)({0, .64f, .30f});
        elf2CarryYaw = elf2Yaw + pi * .5f;
        if (elf2CarryKind == 1) town::prop(out, 16, elf2CarryPos, 0.92f, elf2Yaw);
    }

    // --- ELF 0 (Left Bench, bp={-2.05,0,-5.85}, yaw=0.16): Assembles Wooden Train WHEELS FIRST (Item 6.1)! ---
    {
        const V bp{-2.05f, 0.f, -5.85f};
        const float byaw = 0.16f;
        const float yTop = 0.795f;
        const float sc = 1.02f;
        auto bW = [&](float lx, float ly, float lz) -> V { return bp + ry(byaw)({lx, yTop + ly, lz}); };

        const float ct = ct0;
        const V asmBase = bW(0.06f, 0.f, -0.02f);     // center assembly jig on left bench
        const V tray4 = bW(-0.26f, 0.f,  0.18f);      // Stage 0: golden wheel set FIRST!
        const V tray0 = bW(-0.46f, 0.f, -0.06f);      // Stage 1: wooden chassis fitted onto wheels
        const V tray1 = bW(-0.42f, 0.f,  0.14f);      // Stage 2: red boiler
        const V tray2 = bW(-0.56f, 0.f, -0.20f);      // Stage 3: green cab
        const V tray3 = bW(-0.28f, 0.f, -0.22f);      // Stage 4: black smokestack & brass bell
        const V malletRest = bW(0.46f, 0.03f, -0.10f);

        const V dst0 = asmBase + V{0.f, 0.0f, 0.f};
        const V dst1 = asmBase + ry(byaw)({ 0.00f, 0.082f, 0.f});
        const V dst2 = asmBase + ry(byaw)({-0.145f, 0.082f, 0.f});
        const V dst3 = asmBase + ry(byaw)({ 0.155f, 0.215f, 0.f});
        const V dst4 = asmBase + V{0.f, 0.0f, 0.f};

        V p0 = tray0, p1 = tray1, p2 = tray2, p3 = tray3, p4 = tray4;
        float elfShiftX = 0.0f;
        V lHandW = bW(-0.08f, 0.18f, -0.06f), rHandW = bW(0.20f, 0.22f, -0.06f);
        bool holdMallet = false, emitTrainOnBench = true;
        float malletStrike = 0.f, admireAmt = 0.f;

        if (ct < 3.2f) {
            // Stage 0: WHEELS FIRST! Pick up Golden Wheel Set -> place squarely onto assembly jig!
            float u = ct / 3.2f;
            if (u < .24f) {
                float r = ease(u / .24f);
                elfShiftX = mix(0.f, -.18f, r);
                V g = mix(bW(-.08f, .24f, -.10f), tray4 + V{0, .06f, 0}, r);
                lHandW = g + ry(byaw)({.10f, 0, 0}); rHandW = g + ry(byaw)({-.10f, 0, 0});
            } else if (u < .85f) {
                float c = (u - .24f) / .61f;
                p4 = partMotion(tray4, dst4, c, .24f);
                elfShiftX = mix(-.18f, .04f, ease(c));
                lHandW = p4 + ry(byaw)({.10f, .06f, 0}); rHandW = p4 + ry(byaw)({-.10f, .06f, 0});
            } else {
                p4 = dst4; elfShiftX = .04f;
                lHandW = dst4 + ry(byaw)({.10f, .10f, 0}); rHandW = dst4 + ry(byaw)({-.10f, .10f, 0});
            }
        } else if (ct < 6.4f) {
            // Stage 1: Pick up Chassis -> lift & fit snugly onto the Golden Wheel Set!
            p4 = dst4;
            float u = (ct - 3.2f) / 3.2f;
            if (u < .24f) {
                float r = ease(u / .24f);
                elfShiftX = mix(.04f, -.26f, r);
                V g = mix(dst4 + V{0, .14f, 0}, tray0 + V{0, .06f, 0}, r);
                lHandW = g + ry(byaw)({.11f, 0, 0}); rHandW = g + ry(byaw)({-.11f, 0, 0});
            } else if (u < .85f) {
                float c = (u - .24f) / .61f;
                p0 = partMotion(tray0, dst0, c, .26f);
                elfShiftX = mix(-.26f, .04f, ease(c));
                lHandW = p0 + ry(byaw)({.12f, .06f, 0}); rHandW = p0 + ry(byaw)({-.12f, .06f, 0});
            } else {
                p0 = dst0; elfShiftX = .04f;
                lHandW = dst0 + ry(byaw)({.12f, .10f, 0}); rHandW = dst0 + ry(byaw)({-.12f, .10f, 0});
            }
        } else if (ct < 10.2f) {
            // Stage 2: Pick up Red Boiler -> place onto Chassis -> tap snug with wooden mallet!
            p4 = dst4; p0 = dst0;
            float u = (ct - 6.4f) / 3.8f;
            if (u < .20f) {
                float r = ease(u / .20f);
                elfShiftX = mix(.04f, -.24f, r);
                V g = mix(dst0 + V{0, .18f, 0}, tray1 + V{0, .08f, 0}, r);
                lHandW = g + ry(byaw)({.09f, 0, 0}); rHandW = g + ry(byaw)({-.09f, 0, 0});
            } else if (u < .64f) {
                float c = (u - .20f) / .44f;
                p1 = partMotion(tray1, dst1, c, .28f);
                elfShiftX = mix(-.24f, .04f, ease(c));
                lHandW = p1 + ry(byaw)({.09f, .08f, 0}); rHandW = p1 + ry(byaw)({-.09f, .08f, 0});
            } else {
                p1 = dst1; elfShiftX = .06f; holdMallet = true;
                float hm = (u - .64f) / .36f;
                malletStrike = std::pow(.5f + .5f * std::sin(hm * 4.f * pi), 2.f);
                lHandW = dst1 + ry(byaw)({.10f, .09f, 0});
                rHandW = dst1 + ry(byaw)({-.04f, .18f + .18f * malletStrike, -.04f});
            }
        } else if (ct < 14.0f) {
            // Stage 3: Pick up Green Cab -> fit behind boiler -> tap tight with mallet!
            p4 = dst4; p0 = dst0; p1 = dst1;
            float u = (ct - 10.2f) / 3.8f;
            if (u < .20f) {
                float r = ease(u / .20f);
                elfShiftX = mix(.06f, -.30f, r);
                V g = mix(dst1 + V{0, .18f, 0}, tray2 + V{0, .10f, 0}, r);
                lHandW = g + ry(byaw)({.08f, 0, 0}); rHandW = g + ry(byaw)({-.08f, 0, 0});
            } else if (u < .64f) {
                float c = (u - .20f) / .44f;
                p2 = partMotion(tray2, dst2, c, .30f);
                elfShiftX = mix(-.30f, .02f, ease(c));
                lHandW = p2 + ry(byaw)({.07f, .10f, 0}); rHandW = p2 + ry(byaw)({-.07f, .10f, 0});
            } else {
                p2 = dst2; elfShiftX = .04f; holdMallet = true;
                float hm = (u - .64f) / .36f;
                malletStrike = std::pow(.5f + .5f * std::sin(hm * 4.f * pi), 2.f);
                lHandW = dst2 + ry(byaw)({.08f, .11f, 0});
                rHandW = dst2 + ry(byaw)({-.02f, .22f + .17f * malletStrike, -.04f});
            }
        } else if (ct < 17.2f) {
            // Stage 4: Pick up Smokestack & Bell -> lift & press onto front of boiler!
            p4 = dst4; p0 = dst0; p1 = dst1; p2 = dst2;
            float u = (ct - 14.0f) / 3.2f;
            if (u < .24f) {
                float r = ease(u / .24f);
                elfShiftX = mix(.04f, -.18f, r);
                lHandW = dst1 + ry(byaw)({.08f, .10f, 0});
                rHandW = mix(dst2 + V{0, .18f, 0}, tray3 + V{0, .06f, 0}, r);
            } else if (u < .84f) {
                float c = (u - .24f) / .60f;
                p3 = partMotion(tray3, dst3, c, .24f);
                elfShiftX = mix(-.18f, .06f, ease(c));
                lHandW = dst1 + ry(byaw)({.06f, .10f, 0});
                rHandW = p3 + V{0, .07f, 0};
            } else {
                p3 = dst3; elfShiftX = .06f;
                lHandW = dst1 + ry(byaw)({.06f, .10f, 0});
                rHandW = dst3 + V{0, .10f, 0};
            }
        } else if (ct < 22.4f) {
            // Stage 5: Completed Train! Builder proudly presents it; at ct >= 18.0 Elf 2 lifts & carries it to Santa's sack!
            admireAmt = 1.f;
            elfShiftX = .04f;
            if (elf2CarryKind == 3) {
                emitTrainOnBench = false;
                lHandW = bW(-.16f, .26f, -.04f); rHandW = bW(.18f, .28f + .06f * std::sin(t * 6.f), -.04f); // cheerful wave!
            } else {
                p0 = dst0; p1 = dst1; p2 = dst2; p3 = dst3; p4 = dst4;
                lHandW = p1 + ry(byaw)({.14f, .14f, -.04f});
                rHandW = p1 + ry(byaw)({-.14f, .14f, -.04f});
            }
        } else {
            // Stage 6 [22.4..24.0): Completed train has been delivered to Santa's sack — fresh tray parts ready for next build!
            elfShiftX = -.08f; admireAmt = .4f;
            lHandW = tray4 + V{0, .14f, 0}; rHandW = bW(.10f, .16f, -.06f);
        }

        const V elfPos = bp + ry(byaw)({elfShiftX, 0.f, -0.62f});
        const float elfYaw = byaw;
        auto toLocal = [&](V w) { return ry(-elfYaw)((w - elfPos) * (1.f / sc)); };
        V midFocus = (lHandW + rHandW) * .5f;
        V focusL = toLocal(midFocus);
        float lookYaw = std::clamp(std::atan2(focusL.x, std::max(.15f, focusL.z)), -.55f, .55f);
        float stepAmt = sat(std::fabs(elfShiftX) * 2.2f) * (1.f - admireAmt);

        V rHandOut{}, lHandOut{};
        makeElf(0, elfPos, elfYaw, sc, .24f - .16f * admireAmt, lookYaw * .45f, lookYaw * .55f,
                admireAmt > .5f ? -.04f : .26f, toLocal(lHandW), toLocal(rHandW), t * 4.5f, stepAmt * .35f, &rHandOut, &lHandOut);

        if (emitTrainOnBench) {
            town::prop(out, 44, p0, 0.94f, byaw);
            town::prop(out, 45, p1, 0.94f, byaw);
            town::prop(out, 46, p2, 0.94f, byaw);
            town::prop(out, 47, p3, 0.94f, byaw);
            town::prop(out, 48, p4, 0.94f, byaw);
        } else {
            // All 5 assembled train parts carried rigidly in Elf 2's hands to Santa's sack!
            float cy = elf2CarryYaw;
            V cb = elf2CarryPos;
            town::prop(out, 44, cb, 0.94f, cy);
            town::prop(out, 45, cb + ry(cy)({ 0.00f, 0.082f, 0.f}), 0.94f, cy);
            town::prop(out, 46, cb + ry(cy)({-0.145f, 0.082f, 0.f}), 0.94f, cy);
            town::prop(out, 47, cb + ry(cy)({ 0.155f, 0.215f, 0.f}), 0.94f, cy);
            town::prop(out, 48, cb, 0.94f, cy);
        }
        if (holdMallet) {
            auto& mal = town::prop(out, 42, rHandOut, 0.98f, elfYaw);
            mal.pose.bones[0].r = rx(.60f - 1.15f * malletStrike);
        } else {
            auto& mal = town::prop(out, 42, malletRest, 0.96f, byaw + .85f);
            mal.pose.bones[0].r = rx(pi * .5f);
        }
    }

    // --- ELF 1 (Right Bench, bp={2.00,0,-6.10}, yaw=-0.18): Builds & paints Rocking Horse; Elf 2 collects it when done! ---
    {
        const V bp{2.00f, 0.f, -6.10f};
        const float byaw = -0.18f;
        const float yTop = 0.795f;
        const float sc = 1.02f;
        auto bW = [&](float lx, float ly, float lz) -> V { return bp + ry(byaw)({lx, yTop + ly, lz}); };

        const float ct = ct1;
        const V asmBase = bW(-0.08f, 0.f, -0.02f);
        const float hYaw = byaw - .24f;
        const float hSc = 0.80f;

        const V tray0 = bW(0.38f, 0.f, -0.06f);
        const V tray1 = bW(0.46f, 0.f,  0.14f);
        const V tray2 = bW(0.28f, 0.f, -0.22f);
        const V tray3 = bW(0.26f, 0.f,  0.18f);
        const V brushPot = bW(-0.56f, 0.08f, 0.22f);

        const V dst0 = asmBase;
        const V dst1 = asmBase + V{0.f, 0.052f * hSc, 0.f};
        const V dst2 = asmBase + ry(hYaw)({0.145f * hSc, 0.395f * hSc, 0.f});
        const V dst3 = asmBase + ry(hYaw)({0.00f, 0.415f * hSc, 0.f});

        V p0 = tray0, p1 = tray1, p2 = tray2, p3 = tray3;
        float elfShiftX = -0.04f;
        V lHandW = bW(-0.18f, 0.22f, -0.06f), rHandW = bW(0.10f, 0.22f, -0.06f);
        bool holdBrush = false, emitHorseOnBench = true;
        float admireAmt = 0.f;

        if (ct < 3.4f) {
            float u = ct / 3.4f;
            if (u < .24f) {
                float r = ease(u / .24f);
                elfShiftX = mix(-.04f, .24f, r);
                V g = mix(bW(.05f, .24f, -.10f), tray0 + V{0, .06f, 0}, r);
                lHandW = g + ry(byaw)({.12f, 0, 0}); rHandW = g + ry(byaw)({-.12f, 0, 0});
            } else if (u < .84f) {
                float c = (u - .24f) / .60f;
                p0 = partMotion(tray0, dst0, c, .24f);
                elfShiftX = mix(.24f, -.06f, ease(c));
                lHandW = p0 + ry(byaw)({.12f, .05f, 0}); rHandW = p0 + ry(byaw)({-.12f, .05f, 0});
            } else {
                p0 = dst0; elfShiftX = -.06f;
                lHandW = dst0 + ry(byaw)({.12f, .10f, 0}); rHandW = dst0 + ry(byaw)({-.12f, .10f, 0});
            }
        } else if (ct < 7.2f) {
            p0 = dst0;
            float u = (ct - 3.4f) / 3.8f;
            if (u < .22f) {
                float r = ease(u / .22f);
                elfShiftX = mix(-.06f, .28f, r);
                V g = mix(dst0 + V{0, .18f, 0}, tray1 + V{0, .18f, 0}, r);
                lHandW = g + ry(byaw)({.11f, 0, 0}); rHandW = g + ry(byaw)({-.11f, 0, 0});
            } else if (u < .84f) {
                float c = (u - .22f) / .62f;
                p1 = partMotion(tray1, dst1, c, .28f);
                elfShiftX = mix(.28f, -.06f, ease(c));
                lHandW = p1 + ry(byaw)({.10f, .22f, 0}); rHandW = p1 + ry(byaw)({-.10f, .22f, 0});
            } else {
                p1 = dst1; elfShiftX = -.06f;
                lHandW = dst1 + ry(byaw)({.10f, .26f, 0}); rHandW = dst1 + ry(byaw)({-.10f, .26f, 0});
            }
        } else if (ct < 10.8f) {
            p0 = dst0; p1 = dst1;
            float u = (ct - 7.2f) / 3.6f;
            if (u < .24f) {
                float r = ease(u / .24f);
                elfShiftX = mix(-.06f, .18f, r);
                lHandW = dst1 + ry(byaw)({.06f, .24f, 0});
                rHandW = mix(dst1 + V{0, .24f, 0}, tray2 + V{0, .10f, 0}, r);
            } else if (u < .84f) {
                float c = (u - .24f) / .60f;
                p2 = partMotion(tray2, dst2, c, .24f);
                elfShiftX = mix(.18f, -.06f, ease(c));
                lHandW = dst1 + ry(byaw)({-.04f, .24f, 0});
                rHandW = p2 + V{0, .09f, 0};
            } else {
                p2 = dst2; elfShiftX = -.06f;
                lHandW = dst2 + V{0, .08f, 0}; rHandW = dst1 + ry(byaw)({-.06f, .24f, 0});
            }
        } else if (ct < 14.0f) {
            p0 = dst0; p1 = dst1; p2 = dst2;
            float u = (ct - 10.8f) / 3.2f;
            if (u < .24f) {
                float r = ease(u / .24f);
                elfShiftX = mix(-.06f, .16f, r);
                lHandW = dst2 + V{0, .08f, 0};
                rHandW = mix(dst1 + V{0, .26f, 0}, tray3 + V{0, .04f, 0}, r);
            } else if (u < .84f) {
                float c = (u - .24f) / .60f;
                p3 = partMotion(tray3, dst3, c, .26f);
                elfShiftX = mix(.16f, -.06f, ease(c));
                lHandW = dst2 + V{0, .06f, 0};
                rHandW = p3 + V{0, .05f, 0};
            } else {
                p3 = dst3; elfShiftX = -.06f;
                lHandW = dst2 + V{0, .08f, 0}; rHandW = dst3 + V{0, .07f, 0};
            }
        } else if (ct < 17.6f) {
            p0 = dst0; p1 = dst1; p2 = dst2; p3 = dst3;
            elfShiftX = -.12f; holdBrush = true;
            float pu = (ct - 14.0f) / 3.6f;
            float dip = (pu < .22f) ? ease(pu / .22f) * (1.f - ease((pu - .14f) / .08f)) : 0.f;
            V strokeP = dst1 + ry(hYaw)({.06f * std::sin(t * 4.2f), .24f + .06f * std::cos(t * 3.1f), -.08f});
            rHandW = mix(strokeP, brushPot + V{0, .14f, 0}, dip);
            lHandW = dst2 + V{0, .06f, 0};
        } else if (ct < 22.6f) {
            // Completed rocking horse! At ct >= 18.2 (ct0 in 6.2..10.6), Elf 2 lifts & carries it away to Santa's sack!
            elfShiftX = -.06f; admireAmt = 1.f;
            if (elf2CarryKind == 2) {
                emitHorseOnBench = false;
                lHandW = bW(-.16f, .28f + .06f * std::sin(t * 6.f), -.04f); rHandW = bW(.12f, .24f, -.04f);
            } else {
                p0 = dst0; p1 = dst1; p2 = dst2; p3 = dst3;
                lHandW = dst2 + V{.08f, .10f, 0}; rHandW = dst3 + V{-.08f, .12f, 0};
            }
        } else {
            // Fresh unassembled rocking-horse parts ready for the next build!
            elfShiftX = .04f; admireAmt = .35f;
            lHandW = bW(-.10f, .16f, -.06f); rHandW = tray0 + V{0, .14f, 0};
        }

        const V elfPos = bp + ry(byaw)({elfShiftX, 0.f, -0.62f});
        const float elfYaw = byaw;
        auto toLocal = [&](V w) { return ry(-elfYaw)((w - elfPos) * (1.f / sc)); };
        V midFocus = (lHandW + rHandW) * .5f;
        V focusL = toLocal(midFocus);
        float lookYaw = std::clamp(std::atan2(focusL.x, std::max(.15f, focusL.z)), -.55f, .55f);

        V rHandOut{};
        makeElf(1, elfPos, elfYaw, sc, .22f - .14f * admireAmt, lookYaw * .45f, lookYaw * .55f,
                admireAmt > .5f ? -.04f : .22f, toLocal(lHandW), toLocal(rHandW), t * 4.2f, sat(std::fabs(elfShiftX) * 1.8f) * .3f, &rHandOut);

        if (emitHorseOnBench) {
            town::prop(out, 49, p0, hSc, hYaw);
            town::prop(out, 50, p1, hSc, hYaw);
            town::prop(out, 51, p2, hSc, hYaw);
            town::prop(out, 52, p3, hSc, hYaw);
        } else {
            // All 4 assembled rocking-horse parts carried rigidly in Elf 2's hands to Santa's sack!
            float cy = elf2CarryYaw;
            V cb = elf2CarryPos;
            town::prop(out, 49, cb, hSc, cy);
            town::prop(out, 50, cb + V{0.f, 0.052f * hSc, 0.f}, hSc, cy);
            town::prop(out, 51, cb + ry(cy)({0.145f * hSc, 0.395f * hSc, 0.f}), hSc, cy);
            town::prop(out, 52, cb + ry(cy)({0.00f, 0.415f * hSc, 0.f}), hSc, cy);
        }
        if (holdBrush) {
            auto& br = town::prop(out, 53, rHandOut, 1.0f, elfYaw);
            br.pose.bones[0].r = rx(.95f + .25f * std::sin(t * 4.2f));
        } else {
            auto& br = town::prop(out, 53, brushPot, 0.95f, byaw);
            br.pose.bones[0].r = rz(.14f);
        }
    }

    // Occasional Santa Cameo! (~55% of visits, plus always enabled on seed 42 so it's easy to verify)
    bool hasSanta = (s.seed == 42u) || ((shuffleKey(s.seed ^ 0x5a47a001u) % 100u) < 55u);
    if (hasSanta) {
        const float tEnter = (s.seed == 42u) ? 4.0f : (9.0f + float(s.seed % 9));
        const float st = t - tEnter;
        if (st >= 0.f && st <= 26.f) {
            V startP{5.4f, 0, -4.35f}, checkP{-0.45f, 0, -4.45f}, sackCheckP{2.25f, 0, -4.15f};
            auto santaPath = [&](float u) -> town::Path {
                if (u < 6.5f) {
                    float f = ease(u / 6.5f);
                    return {mix(startP, checkP, f), -pi * .5f + .18f * f};
                }
                if (u < 13.0f) {
                    // Pause warmly inspecting the toymaker's train!
                    float lookF = ease((u - 6.5f) / 1.0f) * (1.f - ease((u - 12.0f) / 1.0f));
                    return {checkP, -pi * .5f - .85f * lookF};
                }
                if (u < 18.5f) {
                    float f = ease((u - 13.0f) / 5.5f);
                    return {mix(checkP, sackCheckP, f), pi * .5f};
                }
                if (u < 21.5f) return {sackCheckP, .35f}; // Wave warmly toward viewer & check sack!
                float f = ease((u - 21.5f) / 4.5f);
                return {mix(sackCheckP, startP, f), pi * .5f};
            };
            auto cur = santaPath(st);
            town::Rig sr(2, cur.p, cur.yaw, 1.02f);
            auto gait = town::walkStyle(2, s.seed);
            float spd = sat(len(santaPath(st + .06f).p - santaPath(st - .06f).p) * 9.f);
            float beat = gait.beat(t, spd), arm = gait.arm * beat, sway = gait.sway * beat;
            float laugh = (st >= 7.5f && st <= 12.0f) ? (.5f + .5f * std::sin(t * 6.f)) : 0.f;
            float wave = ease((st - 18.5f) / .8f) * (1.f - ease((st - 21.2f) / .6f));
            sr.begin(sr.local(town::walkSole(santaPath, st, 0, gait, .105f)),
                     sr.local(town::walkSole(santaPath, st, 1, gait, .105f)),
                     .035f + .025f * laugh, .05f + .04f * laugh, .048f * sway,
                     .18f * std::sin(t * .9f) * (1.f - spd), -.04f * laugh, .55f * sway, spd);
            sr.palm(0, mix(sr.walkHand(0, arm), sr.shoulder(0) + V{.26f + .07f * std::sin(t * 5.5f), .20f, .14f}, wave));
            sr.palm(1, sr.walkHand(1, arm));
            float op = ease(st / .7f) * (1.f - ease((st - 25.0f) / .9f));
            Draw sd; sd.group = Group::Cast; sd.model = 2; sd.pose = sr.pose; sd.scale = 1.02f; sd.opacity = op;
            out.push_back(sd);
        }
    }
}

void collection(const Scene& s, std::vector<Draw>& out) {
    if (s.plate == 32) { performSkiHill(s, out); return; }
    if (s.plate == 33) { performWorkshop(s, out); return; }
    wildlife(s, out); village(s, out);
    // Winter Postcards 2 (3D): Candle & Clove market scene (Plate 25) — remove the Solstice Mill windmill
    // (QuernHouse 20, Sails 21, Millstone 22); sets.cpp places a large photorealistic blinking Christmas tree there.
    if (s.story == Story::Market && s.plate == 25) {
        out.erase(std::remove_if(out.begin(), out.end(), [](const Draw& d) {
            return d.group == Group::Village && (d.model == 20 || d.model == 21 || d.model == 22);
        }), out.end());
    }
    size_t cast = out.size(); town::perform(s, out);
    // Winter Postcards 2 (3D): at home on plate 4 the Nativity stands 0.8 m nearer the lens, so the sheep and the
    // Magi pass in front of the round firs (the original's flat tree cards stood among them). A rigid move keeps
    // every planted foot.
    if (s.story == Story::Nativity && s.plate == 4) for (size_t i = cast; i < out.size(); i++) out[i].pose.world.z += kNativityForward;
    if (s.story == Story::Nativity) polishNativityCast(out, cast, float(s.time));
    if (s.story == Story::Snowman) {
        for (size_t i = cast; i < out.size(); i++) {
            if (out[i].group == Group::Cast && out[i].model == 14) animateSnowmanFace(out[i], float(s.time), s.seed);
        }
    }
    // Winter Postcards 2 (3D): in Gifts on plate 11, all five roadWalkers and ParcelVisit share AvenueTurn's single
    // cross-street row (py 591), so opposite-direction walkers pass head-on through each other at the frame edge.
    // Give each roadWalker (and walker 2's carried lantern) a fixed rigid z-lane inside the 4 m cross-street gap,
    // leaving ParcelVisit at z + 0 and keeping every planted foot intact. Also pause Claudia's departure in
    // ParcelVisit by 2.0 s at t = 17.85 (after her wave ends and before her exit turn starts) so her rightward exit
    // clears the courier's leftward exit instead of crossing through him at t = 21.0.
    if (s.story == Story::Gifts && s.plate == 11 && out.size() >= cast + 6) {
        constexpr float kCrossSlots[2][5] = {
            {-0.60f, 0.60f, -1.18f, 1.18f, -1.68f},
            { 0.60f, -0.60f, 1.18f, -1.18f, 1.68f},
        };
        // Keep roadWalker lanes 2 and 3 clear of ParcelVisit's meeting spot in the centre of the avenue.
        constexpr float kLaneDx[5] = {0.f, 0.f, -2.10f, 1.45f, 0.f};
        constexpr size_t kWalkerIdx[5] = {0, 1, 2, 4, 5};
        int sideCount[2] = {0, 0};
        for (int lane = 0; lane < 5; ++lane) {
            int si = (((s.seed >> (lane + 2)) ^ lane) & 1) ? 1 : 0;
            float dx = kLaneDx[lane], dz = kCrossSlots[si][sideCount[si]++];
            out[cast + kWalkerIdx[lane]].pose.world.x += dx;
            out[cast + kWalkerIdx[lane]].pose.world.z += dz;
            if (lane == 2 && out[cast + 3].model == 10) {
                out[cast + 3].pose.world.x += dx;
                out[cast + 3].pose.world.z += dz;
            }
        }
        if (s.time > 17.85 && s.time <= 44.0) {
            for (size_t i = cast + 6; i < out.size(); ++i) {
                if (out[i].group == Group::Cast && out[i].model == town::Claudia) {
                    float tc = float(s.time < 19.85 ? 17.85 : s.time - 2.0);
                    town::ParcelVisit pv(s);
                    auto a = pv.body(0, tc), b = pv.body(1, tc);
                    auto p = pv.parcels(a, b, tc);
                    pv.hands(b, 1, tc, p);
                    out[i].pose = b.pose;
                    out[i].scale = b.scale;
                    break;
                }
            }
        }
    }
    depot::perform(s, out); sled_hill::perform(s, out);
    if (s.story == Story::ShoreSkate) superior::perform(s, out, kShoreScarf);
    town::backgroundSnowballs(s, out);
    if (s.story == Story::Pond) town::pond(s, out);
    if (s.story == Story::Village) {
        size_t vFirst = out.size();
        village31::perform(s, out); snowyard::perform(s, out);
        polishVillageSnowmanBuild(s, out, vFirst);
    }
    addTownShoppers(s, out);
    enrichSnowballPlay(s, out);
    town::dressClaudia(s.seed, out);
}

void extras(const Scene& s, Visits v, std::vector<Draw>& out, std::vector<ElfTree>& trees) {
    Scene g = s; float t = arrivalClock(s);
    float skyTime = s.plate == 21 ? float(s.time) : t;
    if (v.owl && skyTime >= 0 && skyTime < (s.plate == 21 ? fauna::townFlightSeconds : 16.f)) {
        g.story = Story::Owl; g.time = skyTime; g.crossing = true; wildlife(g, out); g.crossing = false;
    }
    size_t first = out.size();
    if (isAnimal(v.cast)) return;
    if (v.cast == Guest::Sled || v.cast == Guest::Cutter) {
        g.story = v.cast == Guest::Sled ? Story::Sled : Story::Cutter; g.time = t; backgroundTransport(g, out); return;
    }
    if (v.cast != Guest::Elves && v.cast != Guest::Nativity) return;
    V mark = stageMark(s.plate, v.cast), dest = s.cam.ground(mark.x, mark.y), origin{};
    if (v.cast == Guest::Elves) {
        float workTime = std::min(workshop::showTime(161.f), float(s.time) + float(s.seed % 15));
        std::array<workshop::Elf, 2> crew; auto poses = workshop::poses(elfBinds(), workTime, crew, s.seed);
        poses[2].bones[16].offset.y = -30; origin = workshop::tree;
        // The visiting crew brings its fir (scaled with them to the stage mark); its lamps twinkle but never put on the show.
        ElfTree tree; tree.pos = v3(dest); tree.scale = mark.z; tree.clock = workTime; tree.lampClock = float(s.time) + float(s.seed % 15);
        elfHands(poses, workTime, tree); trees.push_back(std::move(tree));
        for (unsigned i = 0; i < 3; i++) { Draw d; d.group = Group::Workshop; d.model = i; d.pose = poses[i]; out.push_back(d); }
    } else {
        g.story = Story::Nativity; g.cam = lensForUp(4); g.time = s.time; origin = g.cam.ground(879, 542); town::nativity(g, out);
        polishNativityCast(out, first, float(s.time));
    }
    moveStage(out, first, origin, dest, mark.z);
}
} // namespace

Lens upstreamLens(int story, int plate) {
    winter::Camera c = lensForUp(plate);
    if (Story(story) == Story::ShoreSkate) c = superior::camera;
    if (Story(story) == Story::Rink || Story(story) == Story::Elves) c = {170, 1050, 2.25f};
    Lens l; l.horizon = c.horizon; l.focal = c.focal; l.eye = c.eye; return l;
}

const std::vector<ElfPiece>& elfPieces() {
    static const std::vector<ElfPiece> pieces = [] {
        using namespace workshop;
        std::vector<ElfPiece> v;
        for (int i = 0; i < 14; i++) {
            const auto& s = stations[i]; float start = visitStart(s.visit);
            if (i % 7 >= 2) v.push_back({ElfPieceKind::Glass, i, toM4(rink::Frame{rink::Rot{}, s.glass}), 0, start + kGlassHung});
            v.push_back({ElfPieceKind::Strand, i, toM4(garland(s.first, s.last, s, 1)), len(s.last - s.first), start + kStrandHung});
        }
        for (int j = 0; j < 18; j++) {
            const auto& f = festoons[j]; Station run{0, {}, f.first, f.last};
            v.push_back({ElfPieceKind::Garland, j, toM4(garland(f.first, f.last, run, 1)), len(f.last - f.first), f.start + kGarlandHung});
        }
        return v;
    }();
    return pieces;
}

// ------------------------------------------------------------------ Milestone 3/4/5 post-passes (Items 4.2-4.6, 5.2-5.3, 6.3, 7.4)

// Items 4.2 & 4.3: Break synchronized Glacier Elf lockstep, add playful personality & outward leg clearance!
void polishGlacierElves(std::array<rink::Pose, 3>& p, float t, uint32_t seed) {
    const auto& binds = elfBinds();
    // Outward radial offset during ground/festoon work (t < 96 s) so elf shins/knees never clip lower tree lights (Item 4.2)
    float groundPhase = 1.f - ease((t - 90.f) / 6.f);
    for (int e = 0; e < 2; e++) {
        V d = p[size_t(e)].world - workshop::tree;
        float r = std::hypot(d.x, d.z);
        if (r > .25f && r < 1.35f && groundPhase > .01f) {
            float push = .13f * groundPhase;
            p[size_t(e)].world.x += (d.x / r) * push;
            p[size_t(e)].world.z += (d.z / r) * push;
        }
        // Independent playful elf personality (Item 4.3): bouncy cheerful reaches, expressive head bobs & partner glances!
        const auto& j = binds[size_t(e)];
        float ph = float(e) * 2.47f + float(seed % 17) * .37f;
        float freq = e == 0 ? 1.85f : 2.35f;
        float bounce = .030f * std::sin(t * freq * 2.f + ph) * (0.4f + 0.6f * groundPhase);
        float sway = .085f * std::sin(t * freq + ph);
        float headYaw = .24f * std::sin(t * (e == 0 ? 1.05f : 1.42f) + ph) + .12f * std::sin(t * 2.7f + ph * 1.3f);
        float headTilt = .13f * std::sin(t * (e == 0 ? 1.65f : 1.28f) + ph + .8f);
        float headNod = -.08f + .10f * std::sin(t * (e == 0 ? 2.15f : 1.72f) + ph);
        // Apply playful chest sway & cheerful head bobs while preserving foot contact & hand attachment
        V chP = p[size_t(e)].bones[CHEST](j[CHEST]);
        Rot chAdd = rz(sway) * rx(bounce);
        p[size_t(e)].bones[CHEST].r = p[size_t(e)].bones[CHEST].r * chAdd;
        p[size_t(e)].bones[CHEST].offset = chP - p[size_t(e)].bones[CHEST].r(j[CHEST]);
        V hdP = p[size_t(e)].bones[HEAD](j[HEAD]);
        p[size_t(e)].bones[HEAD].r = p[size_t(e)].bones[HEAD].r * ry(headYaw) * rz(headTilt) * rx(headNod);
        p[size_t(e)].bones[HEAD].offset = hdP - p[size_t(e)].bones[HEAD].r(j[HEAD]);
        p[size_t(e)].bones[HAIRA] = p[size_t(e)].bones[HEAD];
        p[size_t(e)].bones[HAIRB] = p[size_t(e)].bones[HEAD];
    }
}

// Items 4.4 & 4.6: Conical tree-clearance arm-IK override for Yeti star placement (studies/r1/s14/yeti-arm-motion-study.md)
// + continuous friendly eyelid blinking on bone 15 across every Yeti scene!
void polishYetiStarPlacement(const Scene& s, std::vector<Draw>& draws, double yetiLocalT) {
    // 1) Guarantee smooth natural eyelid blinking on bone 15 for EVERY Yeti instance (Item 4.4)
    const auto& yj = fauna::rigs[fauna::Walker];
    for (auto& d : draws) {
        if (d.group != Group::Wildlife || d.model != fauna::Walker) continue;
        // Check if upstream already applied a blink offset; if bone 15 matches bone 2 exactly, drive natural blink!
        V diff = d.pose.bones[15].offset - d.pose.bones[2].offset;
        if (len(diff) < 1e-4f) {
            float cyc = std::fmod(float(s.time) + float(s.seed % 11) * .37f, 3.8f);
            float blk = (cyc < .18f) ? std::sin(pi * cyc / .18f) : 0.f;
            d.pose.bones[15] = d.pose.bones[2];
            d.pose.bones[15].offset = d.pose.bones[15].offset + d.pose.bones[2].r({0, -.038f * blk, 0});
        }
    }

    // Helper: enforce radial tree-cone clearance on a 3D world point relative to tree axis (tx, tz) & crown height H
    auto clearConeW = [](V pw, float tx, float tz, float H, float R0, float margin) -> V {
        if (pw.y >= H - .10f) return pw; // clear above crown apex
        float frac = sat(1.f - (pw.y - .15f) / std::max(.4f, H - .15f));
        float minR = R0 * std::pow(frac, .82f) + margin;
        float dx = pw.x - tx, dz = pw.z - tz;
        float r = std::hypot(dx, dz);
        if (r < minR) {
            if (r < 1e-4f) { dx = 0; dz = 1; r = 1; }
            pw.x = tx + (dx / r) * minR;
            pw.z = tz + (dz / r) * minR;
        }
        return pw;
    };

    // Helper: solve Yeti arm chain [armBase..armBase+2] with guaranteed tree-cone clearance on BOTH wrist AND elbow!
    auto solveClearedArm = [&](Draw& yeti, int armBase, V wristW, V treeBase, float treeH, float treeR0, float sideSign, Rot palmLocal) {
        auto& p = yeti.pose;
        V shLocal = p.bones[0](yj[armBase]);
        V shW = p.world + ry(p.yaw)(shLocal * yeti.scale);
        V wristCleared = clearConeW(wristW, treeBase.x, treeBase.z, treeH, treeR0, .20f * yeti.scale);
        V endLocal = ry(-p.yaw)((wristCleared - p.world) * (1.f / yeti.scale));

        // Build outward-pointing pole vector directed away from tree trunk + laterally outward!
        V awayW = unit(V{shW.x - treeBase.x, 0.f, shW.z - treeBase.z});
        V sideW{-awayW.z * sideSign, 0.f, awayW.x * sideSign};
        V poleW = unit(awayW * .78f + sideW * .58f + V{0.f, -.18f, 0.f});
        V poleLocal = ry(-p.yaw)(poleW);

        fauna::chain(p, yj, armBase, shLocal, endLocal, poleLocal, palmLocal);

        // Verify solved elbow also clears the foliage cone; if close, rotate pole upward/outward and re-solve!
        V elbW = p.world + ry(p.yaw)(p.bones[armBase + 1](yj[armBase + 1]) * yeti.scale);
        V elbCleared = clearConeW(elbW, treeBase.x, treeBase.z, treeH, treeR0, .24f * yeti.scale);
        if (len(elbCleared - elbW) > .01f) {
            V pushW = unit(V{elbCleared.x - treeBase.x, .35f, elbCleared.z - treeBase.z});
            V pole2 = unit(ry(-p.yaw)(pushW) * .85f + poleLocal * .35f);
            fauna::chain(p, yj, armBase, shLocal, endLocal, pole2, palmLocal);
        }
    };

    // Case A: Plate 22 Glacier Elves Yeti Topper (t in blockingTime 171..186 s)
    if (s.story == Story::Elves && s.plate == 22) {
        float bt = workshop::blockingTime(float(s.time));
        if (bt >= 171.0f && bt < 186.8f) {
            int yIdx = -1, sIdx = -1;
            for (size_t i = 0; i < draws.size(); i++) {
                if (draws[i].group == Group::Wildlife && draws[i].model == fauna::Walker) yIdx = int(i);
                else if (draws[i].group == Group::Wildlife && draws[i].model == fauna::CrownStar) sIdx = int(i);
            }
            if (yIdx >= 0 && sIdx >= 0) {
                Draw& yeti = draws[size_t(yIdx)];
                Draw& star = draws[size_t(sIdx)];
                float raise = ease((bt - 172.90f) / 2.90f);
                float seat = ease((bt - 175.80f) / .85f);
                float release = ease((bt - 176.85f) / 1.32f);
                V shLocal = yeti.pose.bones[0](yj[9]);
                V carryLocal = shLocal + V{.18f, -.32f, .38f};
                V carryW = yeti.pose.world + ry(yeti.pose.yaw)(carryLocal * yeti.scale);
                V crownW = fauna::crownSocket + V{0.f, (1.f - seat) * .095f, 0.f} + fauna::stemGrip;
                V treeB = workshop::tree;
                V away = unit(V{yeti.pose.world.x - treeB.x, 0.f, yeti.pose.world.z - treeB.z});
                V lat{-away.z, 0.f, away.x};
                // 4-phase graceful arc: wide outward sweep clear of fir cone -> overhead hover -> vertical seat -> outward withdrawal!
                float sweepBell = std::sin(pi * sat(raise * 1.05f));
                V liftArcW = mix(carryW, crownW, raise) + (away * .38f + lat * .22f + V{0.f, .24f, 0.f}) * sweepBell;
                float wdOut = ease(release / .42f) * (1.f - ease((release - .42f) / .58f));
                V restW = yeti.pose.world + ry(yeti.pose.yaw)(yeti.pose.bones[11](yj[11]) * yeti.scale);
                V targetW = (release <= 0.f) ? liftArcW
                    : mix(crownW + away * (.38f * wdOut) + V{0.f, .10f * wdOut, 0.f}, restW, ease((release - .30f) / .70f));
                Rot palmLocal = yeti.pose.bones[11].r;
                V gripOffW = ry(yeti.pose.yaw)(palmLocal(fauna::palmGrip - yj[11]) * yeti.scale);
                solveClearedArm(yeti, 9, targetW - gripOffW, treeB, 2.64f, .88f, 1.f, palmLocal);
                if (bt < 176.65f) {
                    Rot tilt = ry(-.49f * (1.f - raise)) * rz(-.26f * (1.f - raise));
                    star.pose.bones[0].r = tilt;
                    V handW = yeti.pose.world + ry(yeti.pose.yaw)(yeti.pose.bones[11](fauna::palmGrip) * yeti.scale);
                    star.pose.world = handW - tilt(fauna::stemGrip);
                }
            }
        }
        return;
    }

    // Case B: Plates 4 & 29 forest star placement (Story::Yeti or Guest::Yeti)
    if ((s.plate == 4 || s.plate == 29) && yetiLocalT >= 0.0) {
        int yIdx = -1;
        std::vector<int> starIdxs;
        for (size_t i = 0; i < draws.size(); i++) {
            if (draws[i].group != Group::Wildlife) continue;
            if (draws[i].model == fauna::Walker) yIdx = int(i);
            else if (draws[i].model == fauna::CrownStar) starIdxs.push_back(int(i));
        }
        if (yIdx >= 0 && !starIdxs.empty()) {
            Draw& yeti = draws[size_t(yIdx)];
            float yt = float(yetiLocalT);
            for (int k = 0; k < 2 && k < int(starIdxs.size()); k++) {
                float at = fauna::forestSeated[k];
                float lift = ease((yt - (at - 2.95f)) / 2.22f);
                float seat = ease((yt - (at - .73f)) / .73f);
                float release = ease((yt - at - .22f) / 1.23f);
                if (lift <= 0.f || release >= 1.f) continue;
                Draw& star = draws[size_t(starIdxs[size_t(k)])];
                Scene ys = s; ys.time = yetiLocalT;
                Draw refStar = fauna::forestStar(ys, k);
                V treeApex = refStar.pose.world;
                V treeBase{treeApex.x, 0.f, treeApex.z};
                int armBase = 9 + k * 3;
                float sideSign = k ? -1.f : 1.f;
                V shLocal = yeti.pose.bones[0](yj[armBase]);
                V carryW = yeti.pose.world + ry(yeti.pose.yaw)((shLocal + V{sideSign * .16f, -.36f, .30f}) * yeti.scale);
                V goalW = treeApex + V{0.f, .10f * (1.f - seat) + fauna::forestStemGrip.y * refStar.scale, 0.f};
                V away = unit(V{yeti.pose.world.x - treeBase.x, 0.f, yeti.pose.world.z - treeBase.z});
                float bell = std::sin(pi * lift);
                V liftW = mix(carryW, goalW, lift) + (away * .34f + V{0.f, .24f, 0.f}) * bell;
                float wdOut = ease(release / .40f) * (1.f - ease((release - .40f) / .60f));
                V restW = yeti.pose.world + ry(yeti.pose.yaw)(yeti.pose.bones[armBase + 2](yj[armBase + 2]) * yeti.scale);
                V targetW = (release <= 0.f) ? liftW
                    : mix(goalW + away * (.32f * wdOut) + V{0.f, .08f * wdOut, 0.f}, restW, ease((release - .32f) / .68f));
                Rot palmLocal = yeti.pose.bones[armBase + 2].r;
                V grip = fauna::forestGrip(k);
                V gripOffW = ry(yeti.pose.yaw)(palmLocal(grip - yj[armBase + 2]) * yeti.scale);
                solveClearedArm(yeti, armBase, targetW - gripOffW, treeBase, treeApex.y, .56f, sideSign, palmLocal);
                if (yt < at) {
                    Rot tilt = rz(sideSign * .31f * (1.f - lift));
                    star.pose.bones[0].r = tilt;
                    V handW = yeti.pose.world + ry(yeti.pose.yaw)(yeti.pose.bones[armBase + 2](grip) * yeti.scale);
                    star.pose.world = handW - ry(star.pose.yaw)(tilt(fauna::forestStemGrip) * star.scale);
                }
            }
        }
    }
}

// Item 5.2: Biomechanical Equine Walk refinement (studies/r1/s14/horse-anatomy-and-gait-study.md) — enhances
// mid-stance fetlock sink, snow-clearing knee/hock swing lift, smooth 2x-stride head-neck balance nod & tail sway!
void polishEquineWalk(std::vector<Draw>& draws, float t) {
    int bodyIdx = -1, legsIdx = -1;
    for (size_t i = 0; i < draws.size(); i++) {
        if (draws[i].group != Group::Village) continue;
        if (draws[i].model == 9) bodyIdx = int(i);
        else if (draws[i].model == 30) legsIdx = int(i);
    }
    if (bodyIdx < 0 || legsIdx < 0) return;
    auto& body = draws[size_t(bodyIdx)].pose;
    auto& legs = draws[size_t(legsIdx)].pose;
    const auto& hb = village_art::HorseBind;
    const auto& lb = village_art::HorseLimbsBind;
    // Estimate stride phase directly from horse world.x / horseStride (1.50 m)
    float cycle = body.world.x / 1.50f;
    float theta = 2.f * pi * (cycle - std::floor(cycle));
    // Smooth 2x-stride equine balance nod cascading with subtle phase lag from withers (15) -> mid-neck (2,3,4) -> poll (13)
    float nodAdd = .052f * std::sin(2.f * theta - .65f);
    float sideSway = .028f * std::sin(theta - .30f);
    V p15 = body.bones[15](hb[15]);
    body.bones[15].r = body.bones[15].r * rz(nodAdd * .55f) * ry(sideSway);
    body.bones[15].offset = p15 - body.bones[15].r(hb[15]);
    for (int i = 0; i < 3; i++) {
        float lag = .045f * std::sin(2.f * theta - 1.05f - .28f * i);
        V pn = body.bones[size_t(2 + i)](hb[size_t(2 + i)]);
        body.bones[size_t(2 + i)].r = body.bones[size_t(2 + i)].r * rz(lag) * ry(sideSway * (.7f + .2f * i));
        body.bones[size_t(2 + i)].offset = pn - body.bones[size_t(2 + i)].r(hb[size_t(2 + i)]);
    }
    V p13 = body.bones[13](hb[13]);
    body.bones[13].r = body.bones[13].r * rz(-.042f * std::sin(2.f * theta - 1.45f)) * ry(sideSway * 1.15f);
    body.bones[13].offset = p13 - body.bones[13].r(hb[13]);
    // Elastic mid-stance fetlock sink (dorsiflexion under load) on each leg bone b+3 while keeping hooves zero-slip!
    static constexpr float kTouch[4] = {0.f, .50f, .25f, .75f};
    for (int k = 0; k < 4; k++) {
        int b = 1 + 4 * k;
        float u = cycle - kTouch[k]; u -= std::floor(u);
        if (u < .63f) {
            float load = std::sin(pi * sat(u / .63f));
            float sink = .16f * load * load; // additional realistic fetlock load dorsiflexion
            V fp = legs.bones[size_t(b + 3)](lb[size_t(b + 3)]);
            legs.bones[size_t(b + 3)].r = legs.bones[size_t(b + 3)].r * rz(sink);
            legs.bones[size_t(b + 3)].offset = fp - legs.bones[size_t(b + 3)].r(lb[size_t(b + 3)]);
        }
    }
    // Natural flowing tail sway counter-phased to hindquarter stride
    V p14 = body.bones[14](hb[14]);
    body.bones[14].r = body.bones[14].r * rx(.09f * std::sin(theta - .5f)) * rz(.05f * std::sin(t * 2.1f));
    body.bones[14].offset = p14 - body.bones[14].r(hb[14]);
}

// Items 5.2 & 5.3: Expressive Reindeer/Caribou head turns & tilts, snow grazing, hoof pawing & playful calf motions!
void enrichReindeerBehavior(std::vector<Draw>& draws, float t, uint32_t seed) {
    int deerIdx = 0;
    for (auto& d : draws) {
        if (d.group != Group::Wildlife || (d.model != fauna::Hind && d.model != fauna::Calf)) continue;
        bool isCalf = (d.model == fauna::Calf);
        int idx = deerIdx++;
        const auto& j = fauna::rigs[d.model];
        auto& p = d.pose;
        float ph = float(idx) * 2.31f + float(seed % 23) * .41f;

        // Detect whether this reindeer is currently standing (vs walking) by checking hoof height above snow
        float maxLift = 0.f;
        for (int k = 0; k < 4; k++) maxLift = std::max(maxLift, p.bones[size_t(5 + 3 * k)](j[size_t(5 + 3 * k)]).y);
        bool standing = (maxLift < .035f);

        // 1) Expressive curious left/right head yaw scans (+-25..36 deg) & endearing lateral head tilts (+-11..17 deg)!
        float scanYaw = (.44f * std::sin(t * (.68f + .14f * idx) + ph) + .18f * std::sin(t * 1.55f + ph * 1.4f));
        float headTilt = (.22f * std::sin(t * (.92f + .18f * idx) + ph + 1.1f)) * (isCalf ? 1.25f : 1.0f);
        float earPerk = .06f * std::sin(t * 2.2f + ph);

        // 2) Periodic natural grazing cycles (both adult hinds & calves bend neck smoothly down to nose the snow!)
        float grazeCycle = std::fmod(t + float(idx) * 7.5f + float(seed % 13), 18.0f);
        float grazeEnv = ease((grazeCycle - 4.0f) / 1.8f) * (1.f - ease((grazeCycle - 10.2f) / 1.8f));
        // Only engage deep grazing when standing or walking slowly so locomotion never looks awkward
        float graze = grazeEnv * (standing ? 1.0f : 0.45f);
        // Check if upstream meadow.inl is already grazing deeply (avoid double-bending into the ground!)
        V curHead = p.bones[2](j[2]);
        if (curHead.y < j[2].y - .38f) graze = 0.f;

        float nibble = graze * .08f * std::sin(t * 6.4f + ph);
        float neckDrop = graze * (isCalf ? .62f : .68f) + nibble * .5f;
        float headDrop = graze * .22f + nibble;

        // Apply neck & head rotations cleanly around their exact bind joints
        V nBase = p.bones[0](j[1]);
        Rot nR = p.bones[1].r * rx(neckDrop) * ry(scanYaw * .38f) * rz(headTilt * .25f);
        p.bones[1] = attach(j[1], nBase, nR);
        V hBase = p.bones[1](j[2]);
        // Ground-safety clamp: ensure muzzle never clips below snow surface y = 0.05!
        V testMuzzle = hBase + (nR * rx(headDrop))({0.f, -.08f, .34f});
        if (testMuzzle.y < .06f) {
            float liftBack = std::min(.45f, (.06f - testMuzzle.y) * 1.8f);
            nR = p.bones[1].r * rx(-liftBack);
            p.bones[1] = attach(j[1], nBase, nR);
            hBase = p.bones[1](j[2]);
        }
        Rot hR = nR * ry(scanYaw * .62f) * rz(headTilt * .75f) * rx(headDrop + earPerk);
        p.bones[2] = attach(j[2], hBase, hR);
        p.bones[15] = p.bones[2];

        // 3) Occasional gentle front-hoof snow-pawing while grazing to uncover winter lichen!
        if (standing && graze > .72f) {
            float pawCycle = std::fmod(grazeCycle, 3.2f);
            float pawEnv = ease((pawCycle - .8f) / .35f) * (1.f - ease((pawCycle - 2.1f) / .35f));
            if (pawEnv > .01f) {
                float pawSwing = std::sin(pawCycle * 6.5f);
                V hip = p.bones[0](j[3]);
                V sole = j[5] + V{0.f, (.11f + .05f * std::max(0.f, pawSwing)) * pawEnv, (.14f * pawSwing) * pawEnv};
                fauna::chain(p, j, 3, hip, sole, {0.f, 0.f, -1.f}, rx(.25f * pawEnv));
            }
        }

        // 4) Playful movements: lively calf prancing hops, playful head-toss/antler flicks & happy tail wags!
        float tailWag = (.24f * std::sin(t * (isCalf ? 6.2f : 3.8f) + ph));
        V tPos = p.bones[0](j[16]);
        p.bones[16] = attach(j[16], tPos, p.bones[0].r * ry(tailWag) * rx(.12f * std::fabs(std::sin(t * 2.5f + ph))));

        if (isCalf) {
            // Playful prancing mini-hop every ~6.5 s (only while upright, not grazing)
            float hopCyc = std::fmod(t + float(idx) * 2.8f, 6.5f);
            if (hopCyc < .75f && graze < .15f) {
                float u = hopCyc / .75f;
                float hopY = .16f * std::sin(pi * u);
                float pitchPlay = -.14f * std::sin(pi * u * 2.f);
                p.world.y += hopY * d.scale;
                V rootP = p.bones[0](j[0]);
                p.bones[0].r = p.bones[0].r * rx(pitchPlay);
                p.bones[0].offset = rootP - p.bones[0].r(j[0]);
            }
        } else if (graze < .1f) {
            // Adult occasional brisk playful antler-shake / proud head toss
            float shakeCyc = std::fmod(t + float(idx) * 4.1f, 11.0f);
            if (shakeCyc < .9f) {
                float env = std::sin(pi * shakeCyc / .9f);
                float sh = .26f * env * std::sin(shakeCyc * 22.f);
                V hb = p.bones[2](j[2]);
                p.bones[2].r = p.bones[2].r * rz(sh) * rx(-.12f * env);
                p.bones[2].offset = hb - p.bones[2].r(j[2]);
                p.bones[15] = p.bones[2];
            }
        }
    }
}

void choreograph(const ChoreoIn& in, ChoreoOut& o) {
    o.actors.clear(); o.yetiStars.clear(); o.elfTrees.clear(); o.glacier = false; o.ladderVisible = false;
    Scene s{Story(in.story), in.plate, in.time, in.seed, lensForUp(in.plate)};
    if (s.story == Story::ShoreSkate) s.cam = superior::camera;
    s.meadowCourt = in.plate == 29 && s.story == Story::Snowballs;
    o.lens = upstreamLens(in.story, in.plate);
    auto v = (in.backgroundLife && in.plate != 32 && in.plate != 33) ? visits(s) : Visits{};
    // Balanced guest-bear cadence matching show.cpp (see yellowstone-frequency-study.md).
    if (v.cast == Guest::Bears && ((shuffleKey(s.seed ^ 0x379df781u) >> 8) & 1u) == 0u) v.cast = Guest::None;
    o.fire = {v.fire.x, v.fire.y, v.fire.z}; o.owl = v.owl; o.guest = int(v.cast);
    // Winter Postcards 2 (3D): move Plate 4 Snowman campfire out from under foreground photoTree(518, 545)
    // and Plate 2 night clearing campfire out from under foreground photoTree(731, 556) into open snow!
    if (s.plate == 4 && s.story == Story::Snowman && v.fire.z > 0.f) o.fire = {578.f, 482.f, .28f};
    if (s.plate == 2 && v.fire.z > 0.f) o.fire = {455.f, 495.f, .26f};
    double start = arrivalStart(s.seed);
    double bear = in.bearStart, yeti = in.yetiStart;
    if (yeti < 0 && v.cast == Guest::Yeti) yeti = start;
    if (bear < 0 && v.cast == Guest::Bears) bear = start;
    if (s.story == Story::Nativity || v.cast == Guest::Nativity) bear = -1;
    if (s.story == Story::Nativity && s.plate == 4) yeti = -1;  // Winter Postcards 2 (3D): see visits.hpp
    Scene footprint = s;
    if (s.story == Story::Elves) footprint.time = workshop::blockingTime(float(s.time));
    if (yeti >= 0 && s.story != Story::Yeti) { footprint.story = Story::Yeti; footprint.time = std::max(0., s.time - yeti); footprint.crossing = true; }

    std::vector<Draw> draws; draws.reserve(256);
    if (s.story == Story::Rink) {
        for (int i = 0; i < 3; i++) {
            Draw d; d.model = unsigned(i); d.pose = rink::skate(rinkBind(i), i, s.time, s.seed);
            auto a = convert(d, ActorGroup::Rink); o.actors.push_back(a);
        }
        return;
    }
    if (s.story == Story::Elves) {
        o.glacier = true;
        yetiTopper(footprint, draws);
        polishYetiStarPlacement(s, draws, -1.0);
        double owlTime = s.time - (workshop::showTime(187.f) + shuffleKey(s.seed ^ 771u) % 4);
        if (in.backgroundLife && shuffleKey(s.seed ^ 311u) % 3 == 0 && owlTime >= 0 && owlTime < 16) {
            Scene owl{Story::Owl, 22, owlTime, s.seed, s.cam, true}; fauna::bird(owl, draws);
        }
        double elapsed = std::min(double(workshop::cycle) - 2.03, s.time);
        float t = float(std::fmod(elapsed, double(workshop::cycle)));
        uint32_t seed = s.seed + uint32_t(elapsed / workshop::cycle);
        std::array<workshop::Elf, 2> crew; auto p = workshop::poses(elfBinds(), t, crew, seed);
        // Item 4.3: Break synchronized elf motion during independent ground & festoon work (t < 96 s) by evaluating
        // Elf 1 at a phase-staggered clock (+3.15 s), smoothly blending back to synchronized t for ladder teamwork!
        float ind = (1.f - ease((t - 86.f) / 10.f)) * ease(t / 1.5f);
        if (ind > .01f) {
            float t1 = std::min(float(workshop::cycle) - 2.03f, t + 3.15f * ind);
            std::array<workshop::Elf, 2> crew1;
            auto p1 = workshop::poses(elfBinds(), t1, crew1, seed ^ 0x51a7u);
            p[1] = p1[1];
        }
        // Items 4.2 & 4.3: Add independent playful personality & outward radial leg clearance from lower tree lights!
        polishGlacierElves(p, t, seed);
        p[2].bones[2 + 14].offset.y = -30;  // the crown star is seated by the Yeti topper
        // The figures freeze at cycle - 2.03 s but the lamps run on the live clock through the 30-s light show.
        o.elfClock = t; o.elfLampClock = float(s.time); o.elfVariant = int(seed % 4);
        ElfTree tree; tree.pos = v3(workshop::tree); tree.clock = t; tree.lampClock = float(s.time); tree.lightShow = true;
        elfHands(p, t, tree); o.elfTrees.push_back(std::move(tree));
        for (unsigned i = 0; i < 3; i++) { Draw d; d.group = Group::Workshop; d.model = i; d.pose = p[i]; draws.push_back(d); }
        auto l = workshop::ladder(workshop::blockingTime(t));
        V foot = workshop::tree + l.at(0, 0), top = workshop::tree + l.at(workshop::length, 0);
        o.ladderFoot = {foot.x, foot.y, foot.z}; o.ladderTop = {top.x, top.y, top.z}; o.ladderVisible = true;
    } else {
        collection(s, draws); extras(s, v, draws, o.elfTrees);
        // Winter Postcards 2 (3D): Plate 20 Superior Shore (open water, Story::Quiet) — add the elves decorating
        // the glowing Christmas tree on the snowy shoreline point in the background (matching Image 1!).
        if (s.plate == 20 && s.story == Story::Quiet) {
            const float ex = 2.6f, ez = -24.5f;
            const float shoreAt = -1.4f + .31f * (-ez) + .0001f * ez * ez + 1.2f * std::sin((-ez) * .35f);
            const float e2 = shoreAt - ex;
            const float ey = mix(-1.2f, .5f + .25f * fbm2(ex * .2f, ez * .2f, 3, 205) + .012f * std::max(0.f, e2), smoothstep(-.5f, 2.5f, e2));
            const float elfScale = 1.28f;
            float workTime = std::min(workshop::showTime(161.f), float(s.time) + float(s.seed % 19));
            std::array<workshop::Elf, 2> crew;
            auto poses = workshop::poses(elfBinds(), workTime, crew, s.seed ^ 2020u);
            poses[2].bones[16].offset.y = -30;
            V dest{ex, ey, ez}, origin = workshop::tree;
            ElfTree tree;
            tree.pos = {ex, ey, ez}; tree.scale = elfScale; tree.clock = workTime; tree.lampClock = float(s.time) + float(s.seed % 19);
            elfHands(poses, workTime, tree);
            o.elfTrees.push_back(std::move(tree));
            size_t firstE = draws.size();
            for (unsigned i = 0; i < 3; i++) {
                Draw d; d.group = Group::Workshop; d.model = i; d.pose = poses[i];
                draws.push_back(d);
            }
            moveStage(draws, firstE, origin, dest, elfScale);
        }
        auto localCall = [&](Story type, double from) {
            if (from < 0 || s.time - from >= trailSeconds || s.time < from || s.story == type) return;
            Scene guest = s; guest.story = type; guest.time = s.time - from; guest.crossing = true; wildlife(guest, draws);
        };
        localCall(Story::Bears, bear); localCall(Story::Yeti, yeti);
        if (s.story == Story::Yeti) forestStars(s, draws);
        else if ((s.plate == 4 || s.plate == 29) && yeti >= 0 && s.time >= yeti) {
            Scene decorator = s; decorator.story = Story::Yeti; decorator.crossing = true; decorator.time = s.time - yeti; forestStars(decorator, draws);
        }
        if (v.cast == Guest::Deer) localCall(Story::Deer, start);
        // Winter Postcards 2 (3D): playful polar bear cub motions (pounce hops, play-bows, sibling/Mom glances, tail wags).
        enrichPolarCubPlay(draws, float(s.time), s.seed);
        // Items 4.4 & 4.6: Yeti blinking eyelids + conical tree-clearance arm IK for forest star placement!
        double yetiLocalT = (s.story == Story::Yeti) ? s.time : ((yeti >= 0 && s.time >= yeti) ? s.time - yeti : -1.0);
        polishYetiStarPlacement(s, draws, yetiLocalT);
        // Item 5.2: Biomechanical equine walk refinement (fetlock load sink, 2x-stride neck balance nod, tail sway).
        polishEquineWalk(draws, float(s.time));
        // Items 5.2 & 5.3: Expressive reindeer head turns/tilts, grazing, front-hoof snow-pawing & playful calf motion!
        enrichReindeerBehavior(draws, float(s.time), s.seed);
        // Item 6.3: Plate 26 Story::Cutter snowball cameo — rescale tiny 0.51f children & snowballs up to true perspective scale!
        if (s.plate == 26 && s.story == Story::Cutter) {
            V courtC = s.cam.ground(272.f, 420.f);
            constexpr float targetSc = 0.88f, origSc = 0.51f;
            for (auto& d : draws) {
                if (d.group == Group::Cast && (d.model == 0 || d.model == 1 || d.model == 9) && d.scale < 0.70f) {
                    float ratio = targetSc / origSc;
                    V rel = d.pose.world - courtC;
                    d.pose.world = courtC + V{rel.x * ratio, rel.y * ratio, rel.z * ratio};
                    d.scale *= ratio;
                }
            }
        }
        // Item 7.4: Plate 26 Story::Sled downhill slope — elevate every sled, rider, walker, towline & puff onto sledSlopeY(x,z)
        // and pitch toboggans + seated riders cleanly along the local downhill grade!
        if (s.plate == 26 && s.story == Story::Sled) {
            for (auto& d : draws) {
                float sx = d.pose.world.x, sz = d.pose.world.z;
                float sy = sledSlopeY(sx, sz);
                d.pose.world.y += sy;
                // Pitch toboggans (Cast 15) & riders flush along the downhill direction!
                bool isSled = (d.group == Group::Cast && d.model == 15);
                if (isSled) {
                    V fwd{std::sin(d.pose.yaw), 0.f, std::cos(d.pose.yaw)};
                    float dy = (sledSlopeY(sx + fwd.x * .35f, sz + fwd.z * .35f) - sledSlopeY(sx - fwd.x * .35f, sz - fwd.z * .35f)) / .70f;
                    float slopePitch = -std::atan(dy);
                    d.pose.bones[0].r = d.pose.bones[0].r * rx(slopePitch);
                }
            }
        }
        // Winter Postcards 2 (3D): Plate 14 (Lighthouse) — bring the snowy owl substantially closer along its camera
        // ray so it reads boldly and prominently in the night sky beside the lighthouse beacon.
        if (s.plate == 14) {
            V eye{0, s.cam.eye, 0};
            for (auto& d : draws) {
                if (d.group == Group::Wildlife && d.model == fauna::Snowy) {
                    V ray = d.pose.world - eye;
                    d.pose.world = eye + ray * 0.42f;
                    d.scale *= 1.24f;
                }
            }
        }
        // Winter Postcards 2 (3D): biomechanical walking gait post-solver (distinct Adult vs. Child gaits,
        // per-person archetypes, ankle heel-strike/toe-off rocker on lifted feet only, hip-shoulder counter-rotation).
        auto makeRot = [](float x, float y, float z) { return ry(y) * rx(x) * rz(z); };
        for (auto& d : draws) {
            bool isHuman = (d.group == Group::Cast && (d.model <= 8 || (d.model >= 22 && d.model <= 24)))
                        || (d.group == Group::Village && ((d.model >= 26 && d.model <= 29) || d.model == 34 || d.model == 35))
                        || (d.group == Group::Workshop && d.model <= 1);
            if (!isHuman) continue;
            // Skip skaters, skiers, seated sleigh/train riders, and Peek rooftop figure.
            if (s.story == Story::ShoreSkate || s.story == Story::Pond || s.story == Story::Sleigh || s.story == Story::Express || s.story == Story::Peek || s.plate == 32) continue;
            if (s.story == Story::Cutter && d.group == Group::Village && d.model == 27) continue;
            auto bArr = bindOf(groupOf(d.group), d.model);
            Bind bj; for (size_t k = 0; k < 19; k++) bj[k] = bArr[k];
            applyBiomechanicalGait(d.pose.bones.data(), bj, float(s.time), s.seed, int(groupOf(d.group)), d.model, d.scale, makeRot);
        }
        unsigned members[4][256]{};
        for (auto& d : draws) d.member = members[int(d.group)][d.model & 255]++;
    }
    for (auto& d : draws) o.actors.push_back(convert(d, groupOf(d.group)));
}

void choreographWipe(WipeKind kind, float t, float dir, uint32_t seed, WipeChoreo& out) {
    out.actors.clear();
    t = clamp(t, 0.f, 1.f);
    const float sgn = dir >= 0.f ? 1.f : -1.f;
    const float dur = 3.2f;
    const float time = t * dur;
    std::vector<Draw> draws;
    draws.reserve(24);

    // Helper: rigid 180-deg Y rotation around (0, 0, zPivot) to flip +X rigs to -X cleanly.
    auto flipToLeft = [](std::vector<Draw>& ds, float zPivot) {
        for (auto& d : ds) {
            d.pose.world.x = -d.pose.world.x;
            d.pose.world.z = 2.f * zPivot - d.pose.world.z;
            d.pose.yaw += pi;
        }
    };

    // Helper: 4-legged quadruped walk/trot cycle on fauna::rigs[model] facing +Z.
    auto quadWalk = [&](unsigned model, V pos, float yaw, float scale, float speed, float strideLen, float duty, float lift, float phaseOff, float glance, unsigned member) {
        const auto& j = fauna::rigs[model];
        Draw d; d.group = Group::Wildlife; d.model = model; d.scale = scale; d.member = member;
        auto& p = d.pose; p.world = pos; p.yaw = yaw;
        float cycle = (time * speed / strideLen) + phaseOff;
        float beat = float(fauna::wrap(cycle, 1.0)) * 2.f * pi;
        const float onset[4] = {.83f, .33f, 0.f, .50f};
        bool bear = (model == fauna::Sow || model == fauna::Cub);

        V soles[4]; float swing[4];
        for (int k = 0; k < 4; ++k) {
            float u = float(fauna::wrap(cycle + onset[k], 1.0));
            float sw = sat((u - duty) / (1.f - duty));
            float arc = std::sin(pi * sw);
            swing[k] = arc;
            // Local Z travel: stance sweeps backward from +stride/2 to -stride/2; swing recovers forward.
            float zOff = (u < duty) ? strideLen * (0.5f - u / duty) : strideLen * (-0.5f + ease(sw));
            V base = j[5 + 3 * k];
            soles[k] = {base.x, lift * arc * arc, base.z + zOff / scale};
        }
        Rot body = rz((bear ? .032f : .020f) * std::sin(beat)) * rx(.028f * std::cos(2.f * beat));
        V root = j[0] + V{(bear ? .020f : .012f) * std::sin(beat), -.032f + .022f * std::cos(2.f * beat), 0};
        for (int k = 0; k < 4; ++k) {
            int i = 3 + 3 * k;
            V h = root + body(j[i] - j[0]), e = soles[k] + V{0, j[i + 2].y, 0};
            float reach = (len(j[i + 1] - j[i]) + len(j[i + 2] - j[i + 1])) * .996f;
            float dx = h.x - e.x, dz = h.z - e.z;
            root.y -= std::max(0.f, h.y - e.y - std::sqrt(std::max(.0001f, reach * reach - dx * dx - dz * dz)));
        }
        p.bones[0] = attach(j[0], root, body);
        Rot neck = body * ry(glance * 0.45f) * rx(bear ? .08f : -.04f + .035f * std::cos(2.f * beat));
        Rot head = body * ry(glance) * rx(bear ? .06f : -.02f + .04f * std::cos(2.f * beat));
        p.bones[1] = attach(j[1], p.bones[0](j[1]), neck);
        p.bones[2] = attach(j[2], p.bones[1](j[2]), head);
        p.bones[15] = p.bones[2];
        p.bones[16] = attach(j[16], p.bones[0](j[16]), body * ry(.16f * std::sin(time * 2.8f + phaseOff * 6.f)));
        for (int k = 0; k < 4; ++k) {
            int i = 3 + 3 * k;
            V h = p.bones[0](j[i]);
            Rot paw = rx(-.16f * swing[k]);
            V e = soles[k] + paw({0, j[i + 2].y, 0});
            V pole{0, 0, k >= 2 ? 1.f : -1.f};
            fauna::chain(p, j, i, h, e, pole, paw);
        }
        draws.push_back(d);
    };

    switch (kind) {
    case WipeKind::Claudia: {
        const float z = -3.50f;
        out.lens = {300, 1200, 1.06f};
        const float x0 = -2.55f, x1 = 2.55f;
        const float speed = (x1 - x0) / dur;
        auto travel = [&](float tt) -> town::Path {
            float x = sgn * (x0 + speed * tt);
            float yaw = sgn > 0 ? (pi * 0.5f - 0.22f) : (-pi * 0.5f + 0.22f);
            return {{x, 0, z}, yaw};
        };
        auto cur = travel(time);
        town::Rig r(town::Claudia, cur.p, cur.yaw, 1.0f);
        auto gait = town::walkStyle(town::Claudia, seed);
        gait.period = 0.92f; // brisk walk past the lens
        float beat = gait.beat(time, 1.0f), arm = gait.arm * beat, sway = gait.sway * beat;
        float glance = -sgn * 0.42f * std::sin(pi * t);
        r.begin(r.local(town::walkSole(travel, time, 0, gait, .095f)),
                r.local(town::walkSole(travel, time, 1, gait, .095f)),
                .028f, .065f, .055f * sway, glance - .06f * sway, .02f * std::sin(time * 1.4f), .65f * sway, 1.0f);
        r.palm(0, r.walkHand(0, arm));
        r.palm(1, r.walkHand(1, arm));
        r.emit(draws);
        // Keep Claudia's canonical leggings (or snow pants on odd seeds) for a crisp close-up silhouette.
        if (seed & 1u) { Draw pants = draws.back(); pants.model = 29; draws.push_back(pants); }
        out.wipeEdgeX = out.lens.project({cur.p.x - sgn * 0.10f, 1.06f, z}).x / 1280.f;
        out.softness = 0.075f;
        break;
    }
    case WipeKind::HorseSleigh: {
        const float z = -5.15f;
        out.lens = {300, 1200, 1.22f};
        // Horse sits +3.02 m ahead of sleigh seat; total rig spans [seat-1.3, seat+4.3].
        const float seat0 = -7.55f, seat1 = 4.45f;
        const float dist = (seat1 - seat0) * t;
        const float seatX = seat0 + dist;
        village_pose::cutterRig(draws, {seatX, 0, z}, dist, time);
        if (sgn < 0) flipToLeft(draws, z);
        // Wipe line tracks the broad sleigh cabin so the horse enters over src0 and the sleigh sweeps src1 in.
        out.wipeEdgeX = out.lens.project({sgn * (seatX + 0.55f), 1.22f, z}).x / 1280.f;
        out.softness = 0.090f;
        break;
    }
    case WipeKind::SantaSleigh: {
        const float z = -5.45f;
        out.lens = {300, 1200, 1.15f};
        const float a0 = -7.85f, a1 = 4.55f;
        const float ax = a0 + (a1 - a0) * t;
        const float ay = 0.48f + 0.28f * (t - 0.5f) + 0.10f * std::sin(pi * t);
        const V anchor{ax, ay, z};

        // Santa's sleigh + seated waving Santa (from cast.hpp santa())
        town::prop(draws, 15, anchor, 1.0f).shadow = true;
        town::Rig sr(2, anchor + V{.11f, .58f, 0}, pi * .5f, .83f);
        sr.begin({.115f, -.54f, .30f}, {-.115f, -.54f, .30f}, .27f, .07f, 0, .28f, -.04f, .10f * std::sin(time * 2.f));
        sr.palm(1, sr.shoulder(1) + V{-.06f, -.21f, .27f});
        sr.palm(0, sr.shoulder(0) + V{.25f, .16f + .05f * std::sin(time * 5.f), .12f});
        sr.emit(draws, true);

        // 4 galloping harnessed reindeer in 2 ranks of 2 + leather traces (from wildlife.hpp flight())
        const auto& j = fauna::rigs[fauna::Harnessed];
        V hitch[2] = {anchor + V{.74f, .10f, -.28f}, anchor + V{.74f, .10f, .28f}};
        for (int k = 0; k < 4; ++k) {
            int rank = k / 2; float side = k % 2 ? 1.f : -1.f;
            float wing = float(fauna::wrap(time * 1.45 + rank * .24 + k * .14, 1.0)) * 2.f * pi;
            Draw d; d.group = Group::Wildlife; d.model = fauna::Harnessed; d.scale = .70f; d.member = unsigned(k);
            auto& p = d.pose;
            p.world = anchor + V{1.95f + rank * 1.85f + side * .18f, .12f * rank - .46f + .075f * std::sin(wing), side * .52f};
            p.yaw = pi * .5f + side * .045f;
            Rot body = rx(-.11f + .065f * std::sin(wing)); p.bones[0] = attach(j[0], j[0], body);
            Rot n = body * rx(-.065f); p.bones[1] = attach(j[1], p.bones[0](j[1]), n);
            Rot head = n * ry(.05f * std::sin(wing)); p.bones[2] = attach(j[2], p.bones[1](j[2]), head);
            p.bones[15] = p.bones[2]; p.bones[16] = p.bones[0];
            for (int a = 0; a < 4; ++a) {
                int i = 3 + a * 3; bool fore = a < 2;
                float ph = wing + (a % 2) * .74f + (fore ? 0.f : 2.63f);
                V root = p.bones[0](j[i]), to = root + V{0, -.60f + .20f * std::cos(ph), .34f * std::sin(ph)};
                fauna::chain(p, j, i, root, to, {0, 0, fore ? -1.f : 1.f}, rx(.40f + .44f * std::cos(ph)));
            }
            draws.push_back(d);
            V collar = p.world + ry(p.yaw)(p.bones[0]({-side * .221f, 1.13f, .48f}) * d.scale);
            V from = hitch[k % 2], diff = collar - from; hitch[k % 2] = collar;
            Draw trace; trace.group = Group::Wildlife; trace.model = fauna::Trace; trace.shadow = false;
            trace.scale = len(diff); trace.pose.world = from; trace.pose.bones[0].r = aim({0, 0, 1}, unit(diff));
            draws.push_back(trace);
        }
        if (sgn < 0) flipToLeft(draws, z);
        out.wipeEdgeX = out.lens.project({sgn * (ax + 0.55f), ay, z}).x / 1280.f;
        out.softness = 0.105f;
        break;
    }
    case WipeKind::Deer: {
        const float z = -4.25f;
        out.lens = {300, 1200, 1.10f};
        const float x = sgn * (-3.55f + 7.10f * t);
        const float yaw = sgn > 0 ? (pi * 0.5f - 0.14f) : (-pi * 0.5f + 0.14f);
        float glance = -sgn * 0.25f * std::sin(pi * t);
        quadWalk(fauna::Hind, {x, 0, z}, yaw, 1.00f, 2.25f, 0.88f, 0.58f, 0.14f, 0.1f, glance, 0);
        out.wipeEdgeX = out.lens.project({x - sgn * 0.18f, 1.10f, z}).x / 1280.f;
        out.softness = 0.085f;
        break;
    }
    case WipeKind::Bear: {
        const float z = -3.85f;
        out.lens = {300, 1200, 0.88f};
        const float sowX = sgn * (-3.45f + 8.10f * t);
        const float cubX = sowX - sgn * 1.45f;
        const float yaw = sgn > 0 ? (pi * 0.5f - 0.14f) : (-pi * 0.5f + 0.14f);
        float glance = -sgn * 0.28f * std::sin(pi * t);
        quadWalk(fauna::Sow, {sowX, 0, z}, yaw, 1.05f, 2.35f, 0.92f, 0.65f, 0.11f, 0.0f, glance, 0);
        quadWalk(fauna::Cub, {cubX, 0, z + 0.22f}, yaw, 0.88f, 2.35f, 0.65f, 0.62f, 0.10f, 0.4f, glance * 1.2f, seed & 1u);
        out.wipeEdgeX = out.lens.project({sowX - sgn * 0.55f, 0.88f, z}).x / 1280.f;
        out.softness = 0.095f;
        break;
    }
    case WipeKind::Owl: {
        const float z = -3.25f;
        out.lens = {300, 1200, 1.05f};
        const float x = sgn * (-2.85f + 5.70f * t);
        const float y = 1.18f - 0.26f * t + 0.07f * std::sin(2.f * pi * 2.15f * time);
        const float yaw = sgn > 0 ? (pi * 0.5f - 0.48f) : (-pi * 0.5f + 0.48f);
        Draw d; d.group = Group::Wildlife; d.model = fauna::Snowy; d.scale = 1.48f; d.shadow = true;
        auto& p = d.pose; p.world = {x, y, z}; p.yaw = yaw;
        const auto& j = fauna::rigs[fauna::Snowy];
        float flap = std::sin(2.f * pi * 2.15f * time + .6f);
        Rot bank = rz(-sgn * 0.18f) * rx(0.16f + 0.05f * std::cos(2.f * pi * 2.15f * time));
        p.bones[0] = attach({}, {}, bank);
        p.bones[2] = attach(j[2], bank(j[2]), bank * ry(-sgn * 0.28f * std::sin(pi * t)));
        for (int k = 0; k < 2; ++k) {
            int i = 3 + k * 3; float side = k ? -1.f : 1.f;
            Rot hum = bank * rz(side * (.12f + .62f * flap));
            Rot feathers = hum * rz(side * (-.10f + .40f * std::sin(2.f * pi * 2.15f * time - .25f)));
            p.bones[i] = attach(j[i], bank(j[i]), hum);
            p.bones[i + 1] = attach(j[i + 1], p.bones[i](j[i + 1]), feathers);
            p.bones[i + 2] = p.bones[i + 1];
        }
        draws.push_back(d);
        out.wipeEdgeX = out.lens.project({x - sgn * 0.08f, y, z}).x / 1280.f;
        out.softness = 0.095f;
        break;
    }
    }

    for (auto& d : draws) out.actors.push_back(convert(d, groupOf(d.group)));
}

const std::array<V3, 19>& bindOf(ActorGroup g, unsigned model) {
    thread_local std::array<V3, 19> scratch;  // meshes are built on worker threads
    auto cvt = [&](const rink::Bind& b) -> const std::array<V3, 19>& {
        for (size_t i = 0; i < 19; i++) scratch[i] = {b[i].x, b[i].y, b[i].z};
        return scratch;
    };
    switch (g) {
    case ActorGroup::Wildlife: return cvt(fauna::rigs[std::min(model, 8u)]);
    case ActorGroup::Cast: {
        if (model == 31) {
            Bind bj = beastBind(Beast::Donkey);
            for (size_t i = 0; i < 19; i++) scratch[i] = bj[i];
            return scratch;
        }
        if (model == 36) return cvt(town::joints[6]); // Adult M skier
        if (model == 37) return cvt(town::joints[7]); // Adult Woman skier
        if (model == 38) return cvt(town::joints[0]); // Child skier
        return cvt(town::joints[std::min(model, unsigned(std::size(town::joints) - 1))]);
    }
    case ActorGroup::Rink: return cvt(rinkBind(int(model)));
    case ActorGroup::Workshop: return cvt(elfBinds()[model == 1 ? 1u : 0u]);
    case ActorGroup::Village: {
        using namespace village_art;
        switch (model) {
        case Locomotive: return cvt(LocomotiveBind);
        case Horse: return cvt(HorseBind);
        case HorseLimbs: return cvt(HorseLimbsBind);
        case StationSign: return cvt(StationSignBind);
        case CutterSign: return cvt(CutterSignBind);
        case SledSign: return cvt(SledSignBind);
        case Clerk: case DriverActor: case village_art::Guest: case Child: case PineBuyer: case TrailHanger: return cvt(village_pose::bind(model));
        default: break;
        }
        static std::array<V3, 19> zero{}; return zero;
    }
    default: { static std::array<V3, 19> zero{}; return zero; }
    }
}

int bindCount(ActorGroup g) {
    switch (g) {
    case ActorGroup::Cast: return int(std::size(town::joints));
    case ActorGroup::Wildlife: return 9;
    case ActorGroup::Village: return int(village_art::Count);
    default: return 3;
    }
}

} // namespace wp
