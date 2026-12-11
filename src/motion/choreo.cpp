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

namespace wp {
namespace {
using namespace winter;
constexpr unsigned kShoreScarf = 200;  // model ids for Superior scarves (firstScarf, firstScarf+1)

winter::Camera lensForUp(int plate) {
    switch (plate) {
    case 4: return {275, 1020, 2.20f};
    case 11: return {344, 960, 2.03f};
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

// Winter Postcards 2 (3D): calm, lifelike idle pose for the Nativity background Donkey (Cast model 31).
Draw makeNativityDonkey(V pos, float yaw, float scale, float t) {
    Bind bj = beastBind(Beast::Donkey);
    auto toV = [](V3 u) -> V { return {u.x, u.y, u.z}; };
    Draw d; d.group = Group::Cast; d.model = 31; d.scale = scale; d.shadow = true;
    auto& p = d.pose; p.world = pos; p.yaw = yaw;
    float breath = std::sin(t * 1.45f);
    float nod = .09f * std::sin(t * .42f + .8f) + .05f * std::sin(t * 1.15f);
    float glance = .24f * std::sin(t * .29f) * (.5f + .5f * std::sin(t * .17f + 1.2f));
    float earTilt = .07f * std::sin(t * 2.1f) * std::pow(.5f + .5f * std::sin(t * .37f), 4.f);
    float tailSwish = .22f * std::sin(t * 1.85f) * std::pow(.5f + .5f * std::sin(t * .41f + .5f), 3.f);
    V b0 = toV(bj[0]), b1 = toV(bj[1]), b2 = toV(bj[2]), b16 = toV(bj[16]);
    Rot body = rx(.008f * breath) * rz(.006f * std::sin(t * .31f));
    p.bones[0] = attach(b0, b0 + V{0, .006f * breath, 0}, body);
    Rot neck = body * ry(glance * .45f) * rx(.06f + nod * .55f);
    p.bones[1] = attach(b1, p.bones[0](b1), neck);
    Rot head = neck * ry(glance * .55f) * rx(.05f + nod * .45f) * rz(earTilt);
    p.bones[2] = attach(b2, p.bones[1](b2), head);
    p.bones[15] = p.bones[2];
    p.bones[16] = attach(b16, p.bones[0](b16), body * ry(tailSwish) * rx(.06f * std::fabs(tailSwish)));
    // Keep all 4 hooves firmly planted at y = 0 (identity leg chains).
    for (int k = 3; k < 15; k++) p.bones[size_t(k)] = {};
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
    // Add the realistic Donkey calmly standing in the open snow background beside the shelter (right-rear,
    // clearly visible past Joseph & the shelter posts and well clear of the foreground trees).
    V donkeyPos = center + V{2.05f * scale, 0.f, -1.65f * scale};
    out.push_back(makeNativityDonkey(donkeyPos, -0.68f, 0.90f * scale, t));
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
// while rolled and stacked (t < 40.8 s); after stacking, the kids step up and place the green garland, 3 coal
// buttons, eyes, carrot nose, and 9-piece coal smile in sequence (t = 40.8..53.6 s) before the 55 s snowball fight.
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
    // Decoration pin coordinates in snowman model space (matching actors.cpp case 30):
    // 6: garland, 7..9: 3 coal buttons, 10: carrot nose, 11: coal eyes, 12: coal smile.
    const V decPin[7] = {
        pins[1] + V{0, .28f, .18f},
        pins[1] + V{0, .12f, rad[1] * .97f},
        pins[1] + V{0, .00f, rad[1] * .97f},
        pins[1] + V{0, -.12f, rad[1] * .97f},
        pins[2] + V{0, .00f, rad[2] * .95f},
        pins[2] + V{0, .06f, rad[2] * .92f},
        pins[2] + V{0, -.07f, rad[2] * .90f},
    };
    struct DecStep { int bone, kid; float t0, t1; };
    static constexpr DecStep steps[7] = {
        { 6, 0, 41.2f, 43.8f}, // Kid 0 wraps green garland around neck
        { 7, 1, 43.9f, 45.2f}, // Kid 1 places top button
        { 8, 1, 45.2f, 46.5f}, // Kid 1 places middle button
        { 9, 1, 46.5f, 47.8f}, // Kid 1 places bottom button
        {11, 0, 47.8f, 49.6f}, // Kid 0 places coal eyes
        {10, 1, 49.6f, 51.4f}, // Kid 1 places carrot nose
        {12, 0, 51.4f, 53.5f}, // Kid 0 places coal mouth
    };
    // Hide all decorations underground until their placement turn begins!
    for (int b = 6; b <= 12; b++) snow.pose.bones[size_t(b)].offset.y = -30.f;

    // During the decorating phase (t in 40.6..54.2), animate the two kids reaching out to attach each decoration!
    auto worldToSnow = [&](V w) -> V { return (w - origin) * (1.f / sc); };
    V handWorld[2] = {origin + V{-.35f, .78f, .42f}, origin + V{.35f, .78f, .42f}};
    if (t >= 40.6f && t < 54.4f && kidIdx[0] >= 0 && kidIdx[1] >= 0) {
        float enter = ease((t - 40.6f) / 1.1f) * (1.f - ease((t - 53.6f) / .8f));
        for (int k = 0; k < 2; k++) {
            auto& kd = out[size_t(kidIdx[k])];
            V basePos = kd.pose.world;
            V targetPos = origin + V{k ? .56f : -.56f, 0.f, .64f};
            V curPos = mix(basePos, targetPos, enter);
            float faceYaw = std::atan2(origin.x - curPos.x, origin.z - curPos.z);
            float curYaw = kd.pose.yaw + std::remainder(faceYaw - kd.pose.yaw, 2 * pi) * enter;
            // Find active reach target for this child right now.
            V reachW = origin + V{0, .95f * sc, .28f * sc};
            float reachAmt = 0.f;
            for (const auto& st : steps) {
                if (st.kid != k) continue;
                float u = (t - st.t0) / (st.t1 - st.t0);
                if (u >= 0.f && u <= 1.15f) {
                    reachAmt = ease(u / .35f) * (1.f - ease((u - .85f) / .30f));
                    reachW = origin + decPin[st.bone - 6] * sc;
                    break;
                }
            }
            // Rebuild child pose cleanly with town::Rig so feet stay planted and active arm reaches to the snowman!
            town::Rig r(unsigned(k), curPos, curYaw, kd.scale);
            r.begin({.095f, 0, .02f}, {-.095f, 0, -.02f}, .04f + .06f * reachAmt, .06f + .10f * reachAmt,
                    (k ? -.05f : .05f) * reachAmt, (k ? -.12f : .12f) * (1.f - .5f * reachAmt), -.10f * reachAmt, 0.f, 0.f);
            int actHand = k ? 0 : 1; // inner hand closer to snowman
            V restAct = r.rest(actHand), restOth = r.rest(1 - actHand);
            V handGoal = mix(restAct, r.local(reachW), reachAmt * enter);
            handWorld[k] = r.palm(actHand, handGoal);
            r.palm(1 - actHand, restOth);
            kd.pose = r.pose;
        }
    }
    for (const auto& st : steps) {
        if (t < st.t0) continue;
        int idx = st.bone - 6;
        if (t >= st.t1) {
            snow.pose.bones[size_t(st.bone)] = {}; // seated cleanly on snowman!
        } else {
            float u = ease((t - st.t0) / (st.t1 - st.t0));
            V fromPin = worldToSnow(handWorld[st.kid]);
            V curPin = mix(fromPin, decPin[idx], smoothstep(.15f, .92f, u));
            snow.pose.bones[size_t(st.bone)] = attach(decPin[idx], curPin, {});
        }
    }
}

// Winter Postcards 2 (3D): Town scene shoppers on Plate 11 (Mountain Avenue) — randomized sidewalk strolling,
// spontaneous window-shopping pauses, entering glowing shopfront doorways, and emerging carrying festive
// shopping bags (Cast 32/33) and wrapped Christmas packages (Cast 34)!
void addTownShoppers(const Scene& s, std::vector<Draw>& out) {
    if (s.plate != 11 || (s.story != Story::Santa && s.story != Story::Lantern && s.story != Story::Gifts)) return;
    const V vanish = s.cam.ground(611, 405);
    const float streetZ = vanish.z;
    // Four distinct sidewalk shoppers in strictly disjoint Z zones (two per side of Mountain Avenue, clear of
    // lampposts at +-7.2, sidewalk spruces, building walls at +-8.5, and central roadway walkers).
    struct ShopperSpec { unsigned model; float side; float zMin, zMax; float scale; int carryKind; };
    const ShopperSpec specs[4] = {
        {6, -1.f, -16.8f, -10.5f, 0.98f, 32}, // Adult in burgundy plaid coat -> left front shop -> bags
        {0,  1.f, -17.5f, -11.2f, 1.00f, 33}, // Child in holly-red parka -> right front shop -> green bag
        {5, -1.f, -27.5f, -20.5f, 0.98f, 32}, // Child in evergreen duffel coat -> left rear shop -> red bag
        {6,  1.f, -28.5f, -21.5f, 0.98f, 34}, // Adult shopper -> right rear shop -> stacked wrapped packages
    };
    const float t = float(s.time);
    for (int idx = 0; idx < 4; idx++) {
        const auto& sp = specs[idx];
        uint32_t kh = shuffleKey(s.seed ^ uint32_t(idx + 1) * 0x4a7b2c1du);
        // Randomized itinerary cycle: stroll in -> window look -> enter door -> inside dwell -> exit with bags -> stroll out.
        const float period = 36.f + hash01(kh ^ 1u) * 14.f;
        const float phaseOff = hash01(kh ^ 2u) * period;
        const float ct = std::fmod(t + phaseOff, period);
        const float zDoor = mix(sp.zMin + 1.5f, sp.zMax - 1.5f, hash01(kh ^ 3u));
        const float dirZ = (kh & 16u) ? 1.f : -1.f;
        const float zStart = dirZ > 0 ? sp.zMin : sp.zMax;
        const float zEnd   = dirZ > 0 ? sp.zMax : sp.zMin;
        auto sidewalkX = [&](float z) { return sp.side * 5.95f + vanish.x * (z / streetZ); };
        auto doorX     = [&](float z) { return sp.side * 7.72f + vanish.x * (z / streetZ); };

        // Timeline segments within [0, period]:
        const float tPause0 = 5.5f + hash01(kh ^ 4u) * 2.0f, tPause1 = tPause0 + 2.4f;
        const float tDoorArr = 12.5f, tEnterEnd = 15.0f, tExitStart = 21.5f, tExitEnd = 24.0f;

        auto routeAt = [&](float at) -> town::Path {
            float u = std::fmod(at + phaseOff + period * 10.f, period);
            if (u < tDoorArr) {
                // Organic approach with a spontaneous window-shopping pause!
                float moveT = u < tPause0 ? u : (u < tPause1 ? tPause0 : u - (tPause1 - tPause0));
                float totalMove = tDoorArr - (tPause1 - tPause0);
                float f = ease(moveT / totalMove);
                float z = mix(zStart, zDoor, f);
                float wander = .24f * std::sin(f * pi * 2.f + hash01(kh ^ 5u) * 6.f);
                float x = sidewalkX(z) + wander;
                float yaw = dirZ > 0 ? 0.f : pi;
                if (u >= tPause0 - .5f && u <= tPause1 + .5f) {
                    float lookF = ease((u - (tPause0 - .5f)) / .5f) * (1.f - ease((u - tPause1) / .5f));
                    float shopYaw = sp.side > 0 ? (pi * .5f) : (-pi * .5f);
                    yaw += std::remainder(shopYaw - yaw, 2 * pi) * lookF;
                }
                return {{x, 0, z}, yaw};
            }
            if (u < tEnterEnd) {
                // Turn cleanly into the lit shop doorway and step across threshold.
                float f = ease((u - tDoorArr) / (tEnterEnd - tDoorArr));
                float x = mix(sidewalkX(zDoor), doorX(zDoor), f);
                return {{x, 0, zDoor}, sp.side > 0 ? (pi * .5f) : (-pi * .5f)};
            }
            if (u < tExitStart) {
                return {{doorX(zDoor), 0, zDoor}, sp.side > 0 ? (-pi * .5f) : (pi * .5f)};
            }
            if (u < tExitEnd) {
                // Step back out of the doorway onto the sidewalk holding bags/packages!
                float f = ease((u - tExitStart) / (tExitEnd - tExitStart));
                float x = mix(doorX(zDoor), sidewalkX(zDoor), f);
                return {{x, 0, zDoor}, sp.side > 0 ? (-pi * .5f) : (pi * .5f)};
            }
            // Stroll away along the snowy avenue carrying festive purchases.
            float f = ease((u - tExitEnd) / (period - tExitEnd));
            float z = mix(zDoor, zEnd, f);
            float wander = .22f * std::sin(f * pi * 2.f + 1.3f);
            float x = sidewalkX(z) + wander;
            float yaw = dirZ > 0 ? 0.f : pi;
            return {{x, 0, z}, yaw};
        };

        // Smooth fade inside the shop interior (hidden during dwell inside the building!).
        float opacity = 1.f;
        if (ct >= tEnterEnd - .55f && ct <= tExitStart + .55f) {
            if (ct < tEnterEnd) opacity = 1.f - ease((ct - (tEnterEnd - .55f)) / .55f);
            else if (ct > tExitStart) opacity = ease((ct - tExitStart) / .55f);
            else opacity = 0.f;
        }
        if (opacity <= 0.01f) continue;

        bool carrying = (ct >= tExitStart);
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
            // Two-handed stacked package carry in front of chest.
            V boxLocal{0, r.shoulder(0).y - .30f, .27f};
            leftHandW = r.palm(0, boxLocal + V{.12f, 0, 0});
            rightHandW = r.palm(1, boxLocal + V{-.12f, 0, 0});
            V boxW = (leftHandW + rightHandW) * .5f - V{0, .06f, 0};
            auto& pkg = town::prop(out, 34, boxW, sp.scale, cur.yaw);
            pkg.opacity = opacity;
        } else if (carrying) {
            // Shopping bag(s) swinging gently from hand(s) as shopper walks out of store!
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
}

// Winter Postcards 2 (3D): Santa's Workshop choreography (Plate 33, Story::Workshop) — 3 lively elves building,
// hammering, painting & wrapping Christmas toys at workbenches, plus a heartwarming occasional Santa cameo!
void performWorkshop(const Scene& s, std::vector<Draw>& out) {
    const float t = float(s.time);
    // Static handcrafted toys resting on the carpenter workbenches & Santa's overflowing red toy sack!
    town::prop(out, 40, {-1.78f, .795f, -5.80f}, 0.92f,  .32f); // Wooden toy train on left bench
    town::prop(out, 39, { 2.08f, .795f, -6.08f}, 0.78f, -.45f); // Rocking horse on right bench
    town::prop(out, 41, { 2.60f, .795f, -5.98f}, 0.92f, -.25f); // Painted nutcracker on right bench
    town::prop(out, 34, { 0.12f, .795f, -8.32f}, 1.00f,  .12f); // Wrapped presents on back bench
    town::prop(out, 43, { 3.55f, .00f,  -4.65f}, 1.12f, -.35f); // Santa's overflowing red velvet toy sack

    // Helper: build an animated Workshop Elf (models 0, 1, 3) on Cast child/elf-scale rig (uses elfBinds()[0/1] exact match!).
    auto makeElf = [&](unsigned wModel, V pos, float yaw, float scale, float lean, float headYaw, float headPitch,
                       V lHandLocal, V rHandLocal, float walkPhase, float walkAmt, V* outRightHandW = nullptr) {
        const auto& j = elfBinds()[wModel == 1 ? 1 : 0];
        Draw d; d.group = Group::Workshop; d.model = wModel; d.scale = scale; d.shadow = true;
        auto& p = d.pose; p.world = pos; p.yaw = yaw;
        float bob = .018f * std::fabs(std::sin(walkPhase)) * walkAmt;
        float sway = .045f * std::sin(walkPhase) * walkAmt;
        Rot pelvR = rx(lean * .35f) * rz(sway * .5f);
        p.bones[PELVIS] = attach(j[PELVIS], j[PELVIS] + V{0, -bob, 0}, pelvR);
        Rot chR = pelvR * rx(lean * .65f) * ry(-sway * 1.4f);
        p.bones[CHEST] = attach(j[CHEST], p.bones[PELVIS](j[CHEST]), chR);
        Rot hdR = chR * ry(headYaw) * rx(headPitch);
        p.bones[HEAD] = attach(j[HEAD], p.bones[CHEST](j[HEAD]), hdR);
        p.bones[HAIRA] = p.bones[HEAD]; p.bones[HAIRB] = p.bones[HEAD];
        // Legs: planted or walking cleanly!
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
            float maxR = (la + lb) * .985f, L = std::clamp(len(line), .05f, maxR);
            V axis = unit(line);
            float along = std::clamp((la * la - lb * lb + L * L) / (2.f * L), -la * .98f, la * .98f);
            V pole{sd ? -.5f : .5f, -.3f, -.7f};
            V elbow = root + axis * along + unit(pole - axis * dot(pole, axis)) * std::sqrt(std::max(0.f, la * la - along * along));
            V end = root + axis * L;
            p.bones[sh] = attach(j[sh], root, aim(j[el] - j[sh], elbow - root));
            p.bones[el] = attach(j[el], elbow, aim(j[wr] - j[el], end - elbow));
            p.bones[wr] = attach(j[wr], end, p.bones[el].r);
            if (sd == 1 && outRightHandW) *outRightHandW = pos + ry(yaw)(end * scale);
        }
        out.push_back(d);
    };

    // Elf 0 (Toymaker at left bench): hammering wooden toy train rhythmically with wooden mallet (Cast 42)!
    {
        float workCycle = std::fmod(t, 6.5f);
        bool admire = workCycle > 4.6f;
        float strike = admire ? 0.f : std::pow(.5f + .5f * std::sin(t * 9.5f), 2.f);
        V lHand{ .14f, .78f, .34f};
        V rHand{-.12f, .80f + .26f * strike, .34f - .06f * strike};
        V malletW{};
        makeElf(0, {-2.32f, 0, -6.54f}, .32f, 1.04f, .14f - .08f * (admire ? 1.f : 0.f),
                admire ? .28f * std::sin(t * 1.4f) : .06f, admire ? -.05f : .22f, lHand, rHand, 0.f, 0.f, &malletW);
        auto& mal = town::prop(out, 42, malletW, 1.0f, .32f);
        mal.pose.bones[0].r = rx(.65f - 1.15f * strike);
    }
    // Elf 1 (Painter at right bench): delicately painting the wooden rocking horse & nutcracker!
    {
        float stroke = std::sin(t * 3.8f);
        float dip = std::pow(.5f + .5f * std::sin(t * .95f), 6.f);
        V lHand{ .16f, .78f, .32f};
        V rHand{-.10f + .08f * stroke, .88f + .09f * std::cos(t * 2.6f) - .10f * dip, .35f};
        makeElf(1, {1.58f, 0, -6.78f}, .18f, 1.04f, .12f, .14f * std::sin(t * 1.1f), .18f, lHand, rHand, 0.f, 0.f);
    }
    // Elf 2 (Wrapper & Gift Runner, navy/apron Workshop model 3): carries wrapped presents from back bench to Santa's sack!
    {
        const float period = 14.f;
        float ct = std::fmod(t + float(s.seed % 11), period);
        V benchP{0.15f, 0, -7.60f}, sackP{2.75f, 0, -4.95f};
        float go = ease((ct - 2.0f) / 4.2f) * (1.f - ease((ct - 8.2f) / 4.4f));
        V pos = mix(benchP, sackP, go);
        bool moving = (ct > 2.0f && ct < 6.2f) || (ct > 8.2f && ct < 12.6f);
        float yaw = (ct < 7.2f) ? std::atan2(sackP.x - benchP.x, sackP.z - benchP.z)
                                : std::atan2(benchP.x - sackP.x, benchP.z - sackP.z);
        bool carrying = (ct >= 1.4f && ct <= 7.6f);
        V lH = carrying ? V{ .13f, .68f, .24f} : V{ .18f, .52f, .12f * std::sin(t * 7.f)};
        V rH = carrying ? V{-.13f, .68f, .24f} : V{-.18f, .52f, -.12f * std::sin(t * 7.f)};
        makeElf(3, pos, yaw, 1.00f, .06f, .10f * std::sin(t * 1.5f), .04f, lH, rH, t * 7.8f, moving ? 1.f : 0.f);
        if (carrying) {
            V boxW = pos + ry(yaw)({0, .62f, .26f});
            town::prop(out, 16, boxW, 0.92f, yaw);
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

void choreograph(const ChoreoIn& in, ChoreoOut& o) {
    o.actors.clear(); o.yetiStars.clear(); o.elfTrees.clear(); o.glacier = false; o.ladderVisible = false;
    Scene s{Story(in.story), in.plate, in.time, in.seed, lensForUp(in.plate)};
    if (s.story == Story::ShoreSkate) s.cam = superior::camera;
    s.meadowCourt = in.plate == 29 && s.story == Story::Snowballs;
    o.lens = upstreamLens(in.story, in.plate);
    auto v = (in.backgroundLife && in.plate != 32 && in.plate != 33) ? visits(s) : Visits{};
    o.fire = {v.fire.x, v.fire.y, v.fire.z}; o.owl = v.owl; o.guest = int(v.cast);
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
        double owlTime = s.time - (workshop::showTime(187.f) + shuffleKey(s.seed ^ 771u) % 4);
        if (in.backgroundLife && shuffleKey(s.seed ^ 311u) % 3 == 0 && owlTime >= 0 && owlTime < 16) {
            Scene owl{Story::Owl, 22, owlTime, s.seed, s.cam, true}; fauna::bird(owl, draws);
        }
        double elapsed = std::min(double(workshop::cycle) - 2.03, s.time);
        float t = float(std::fmod(elapsed, double(workshop::cycle)));
        uint32_t seed = s.seed + uint32_t(elapsed / workshop::cycle);
        std::array<workshop::Elf, 2> crew; auto p = workshop::poses(elfBinds(), t, crew, seed);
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
