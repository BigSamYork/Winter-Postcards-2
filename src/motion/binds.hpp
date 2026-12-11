#pragma once
// Bind tables (rest joints, metres) taken from the original rigs via docs/spec.
// Human: 0 pelvis 1 chest 2 head 3-5 L hip/knee/ankle 6-8 L shoulder/elbow/wrist
//        9-14 right side (mirrored) 15/16 hair/hat/scarf 17/18 soles.
// Quadruped: 0 body 1 neck 2 head 3-5 fore-L 6-8 fore-R 9-11 hind-L 12-14 hind-R
//            15 eyelid 16 tail root 17 nose 18 brow.
#include "rig.hpp"

namespace wp {

enum class Body : int { AdultM, Woman, Joseph, Magus, ChildA, ChildB, Elf, Count };

inline Bind humanBind(Body b) {
    struct Row { V3 pelvis, chest, head, hip, knee, ankle, shoulder, elbow, wrist, hairA, hairB, sole; };
    static const Row rows[] = {
        {{0, .963f, -.067f}, {0, 1.200f, -.025f}, {0, 1.660f, .049f}, {.114f, .968f, -.004f}, {.157f, .549f, .032f}, {.216f, .076f, .018f}, {.195f, 1.450f, .022f}, {.368f, 1.251f, .020f}, {.513f, 1.110f, .231f}, {0, 1.558f, .015f}, {0, 1.558f, .015f}, {.216f, .009f, .083f}},
        {{0, .889f, -.066f}, {0, 1.129f, .012f}, {0, 1.561f, .048f}, {.101f, .874f, .019f}, {.143f, .480f, .052f}, {.173f, .073f, .034f}, {.165f, 1.356f, .023f}, {.335f, 1.172f, .027f}, {.452f, 1.042f, .171f}, {.037f, 1.444f, -.045f}, {.048f, 1.376f, -.116f}, {.173f, -.003f, .109f}},
        {{0, .940f, -.066f}, {0, 1.173f, -.024f}, {0, 1.621f, .048f}, {.111f, .945f, -.004f}, {.154f, .514f, .031f}, {.199f, .073f, .019f}, {.191f, 1.417f, .022f}, {.360f, 1.223f, .019f}, {.494f, 1.095f, .209f}, {0, 1.523f, .015f}, {0, 1.523f, .015f}, {.196f, .007f, .083f}},
        {{0, .907f, -.061f}, {0, 1.125f, -.048f}, {0, 1.533f, .035f}, {.116f, .889f, -.004f}, {.151f, .518f, .027f}, {.169f, .067f, -.003f}, {.175f, 1.350f, .008f}, {.332f, 1.182f, .022f}, {.445f, 1.076f, .180f}, {0, 1.451f, .009f}, {0, 1.451f, .009f}, {.166f, .005f, .066f}},
        {{0, .618f, -.040f}, {0, .770f, .005f}, {0, 1.066f, .026f}, {.070f, .612f, .026f}, {.104f, .323f, .037f}, {.132f, .054f, .011f}, {.107f, .928f, .011f}, {.224f, .798f, .003f}, {.308f, .719f, .121f}, {.025f, .985f, -.040f}, {.033f, .944f, -.084f}, {.128f, 0, .053f}},
        {{0, .655f, -.050f}, {0, .832f, -.013f}, {0, 1.153f, .047f}, {.080f, .668f, -.001f}, {.107f, .384f, .040f}, {.150f, .054f, .010f}, {.136f, 1.000f, .013f}, {.252f, .868f, .013f}, {.349f, .775f, .149f}, {0, 1.083f, .010f}, {0, 1.083f, .010f}, {.148f, .006f, .053f}},
        {{0, .635f, -.048f}, {0, .806f, .009f}, {0, 1.118f, .031f}, {.073f, .625f, .013f}, {.103f, .342f, .036f}, {.126f, .052f, .023f}, {.118f, .970f, .016f}, {.238f, .838f, .019f}, {.322f, .746f, .122f}, {.024f, 1.032f, -.030f}, {.032f, .986f, -.077f}, {.126f, .001f, .072f}},
    };
    const Row& r = rows[int(b)];
    auto mir = [](V3 v) { return V3{-v.x, v.y, v.z}; };
    Bind j{};
    j[PELVIS] = r.pelvis; j[CHEST] = r.chest; j[HEAD] = r.head;
    j[LHIP] = r.hip; j[LKNEE] = r.knee; j[LANKLE] = r.ankle; j[LSHOULDER] = r.shoulder; j[LELBOW] = r.elbow; j[LWRIST] = r.wrist;
    j[RHIP] = mir(r.hip); j[RKNEE] = mir(r.knee); j[RANKLE] = mir(r.ankle); j[RSHOULDER] = mir(r.shoulder); j[RELBOW] = mir(r.elbow); j[RWRIST] = mir(r.wrist);
    j[HAIRA] = r.hairA; j[HAIRB] = r.hairB; j[LSOLE] = r.sole; j[RSOLE] = mir(r.sole);
    return j;
}

enum class Beast : int { Sow, Cub, Hind, Calf, Yeti, Owl, Lamb, Donkey, Count };

inline Bind beastBind(Beast b) {
    Bind j{};
    auto limbs = [&](V3 f0, V3 f1, V3 f2, V3 h0, V3 h1, V3 h2) {
        auto mir = [](V3 v) { return V3{-v.x, v.y, v.z}; };
        j[3] = f0; j[4] = f1; j[5] = f2; j[6] = mir(f0); j[7] = mir(f1); j[8] = mir(f2);
        j[9] = h0; j[10] = h1; j[11] = h2; j[12] = mir(h0); j[13] = mir(h1); j[14] = mir(h2);
    };
    switch (b) {
    case Beast::Sow:
        j[0] = {0, .81f, -.10f}; j[1] = {0, .88f, .39f}; j[2] = {0, 1.052f, .943f};
        limbs({.235f, .86f, .42f}, {.268f, .465f, .28f}, {.267f, .098f, .456f}, {.255f, .79f, -.655f}, {.268f, .485f, -.475f}, {.267f, .098f, -.72f});
        j[15] = j[2]; j[16] = {0, .95f, -1.0f}; j[17] = {0, 1.046f, 1.42f}; j[18] = {0, 1.287f, 1.009f}; break;
    case Beast::Cub:
        j[0] = {0, .62f, -.10f}; j[1] = {0, .68f, .24f}; j[2] = {0, .795f, .625f};
        limbs({.201f, .67f, .311f}, {.223f, .367f, .214f}, {.222f, .078f, .347f}, {.219f, .645f, -.485f}, {.223f, .398f, -.336f}, {.222f, .078f, -.53f});
        j[15] = j[2]; j[16] = {0, .746f, -.704f}; j[17] = {0, .789f, .957f}; j[18] = {0, 1.076f, .661f}; break;
    case Beast::Hind: case Beast::Calf: {
        j[0] = {0, .99f, -.10f}; j[1] = {0, 1.028f, .387f}; j[2] = {0, 1.602f, .937f};
        limbs({.169f, 1.079f, .341f}, {.190f, .614f, .202f}, {.193f, .102f, .363f}, {.183f, 1.033f, -.552f}, {.190f, .648f, -.314f}, {.193f, .102f, -.571f});
        j[15] = j[2]; j[16] = {0, 1.18f, -.732f}; j[17] = j[2] + V3{0, -.138f, .417f}; j[18] = j[2] + V3{0, .08f, .05f};
        if (b == Beast::Calf) for (auto& v : j) v = v * .83f;
        break;
    }
    case Beast::Yeti: {
        // Biped: 3-5 L leg, 6-8 R leg, 9-11 L arm, 12-14 R arm.
        auto mir = [](V3 v) { return V3{-v.x, v.y, v.z}; };
        j[0] = {0, 1.03f, 0}; j[1] = {0, 1.69f, .047f}; j[2] = {0, 1.84f, .096f};
        j[3] = {.193f, 1.01f, -.024f}; j[4] = {.201f, .573f, .118f}; j[5] = {.198f, .126f, -.035f};
        j[6] = mir(j[3]); j[7] = mir(j[4]); j[8] = mir(j[5]);
        j[9] = {.368f, 1.614f, -.012f}; j[10] = {.525f, 1.233f, -.121f}; j[11] = {.542f, .894f, .052f};
        j[12] = mir(j[9]); j[13] = mir(j[10]); j[14] = mir(j[11]);
        j[15] = j[2]; j[16] = j[0]; j[17] = {.198f, 0, .08f}; j[18] = {-.198f, 0, .08f}; break;
    }
    case Beast::Owl: {
        auto mir = [](V3 v) { return V3{-v.x, v.y, v.z}; };
        j[0] = {0, 0, 0}; j[1] = {0, .07f, .1f}; j[2] = {0, .118f, .16f};
        j[3] = {.09f, .08f, .052f}; j[4] = {.393f, .105f, .12f}; j[5] = {.59f, .089f, .067f};
        j[6] = mir(j[3]); j[7] = mir(j[4]); j[8] = mir(j[5]);
        j[9] = {.04f, -.08f, .03f}; j[10] = {.04f, -.13f, .05f}; j[11] = {.04f, -.15f, .07f};
        j[12] = mir(j[9]); j[13] = mir(j[10]); j[14] = mir(j[11]);
        j[15] = j[2]; j[16] = {0, -.02f, -.2f}; j[17] = j[2] + V3{0, 0, .06f}; j[18] = j[2] + V3{0, .05f, 0}; break;
    }
    case Beast::Lamb: {
        // Original lamb faces +x; rotated here to face +z (x' = -z, z' = x), +x = left.
        auto r = [](float x, float y, float z) { return V3{-z, y, x}; };
        j[0] = r(0, .34f, 0); j[1] = r(.196f, .402f, 0); j[2] = r(.382f, .519f, 0);
        // fore-L, fore-R, hind-L, hind-R using the original k1 LF, k3 RF, k0 LH, k2 RH (left = -z originally).
        j[3] = r(.179f, .343f, -.099f); j[4] = r(.218f, .174f, -.119f); j[5] = r(.172f, .05f, -.129f);
        j[6] = r(.221f, .343f, .099f); j[7] = r(.26f, .174f, .119f); j[8] = r(.214f, .05f, .129f);
        j[9] = r(-.221f, .343f, -.099f); j[10] = r(-.273f, .174f, -.119f); j[11] = r(-.228f, .05f, -.129f);
        j[12] = r(-.179f, .343f, .099f); j[13] = r(-.231f, .174f, .119f); j[14] = r(-.186f, .05f, .129f);
        j[15] = j[2]; j[16] = r(-.27f, .40f, 0); j[17] = j[2] + V3{0, -.03f, .09f}; j[18] = j[2] + V3{0, .05f, 0}; break;
    }
    case Beast::Donkey: {
        // Sturdy Nativity donkey facing +z (~1.12 m at withers).
        j[0] = {0, .86f, -.08f}; j[1] = {0, .96f, .34f}; j[2] = {0, 1.32f, .70f};
        limbs({.16f, .86f, .30f}, {.165f, .48f, .24f}, {.165f, .08f, .29f}, {.17f, .86f, -.46f}, {.175f, .50f, -.38f}, {.175f, .08f, -.48f});
        j[15] = j[2]; j[16] = {0, .95f, -.64f}; j[17] = j[2] + V3{0, -.16f, .30f}; j[18] = j[2] + V3{0, .08f, .04f};
        break;
    }
    default: break;
    }
    return j;
}

} // namespace wp
