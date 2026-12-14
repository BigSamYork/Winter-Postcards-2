#include "actors.hpp"
#include "characters.hpp"
#include "../world/props.hpp"
#include "../core/random.hpp"

namespace wp {

namespace {
Paint P(V3 c, uint8_t m) { return {c, m}; }
Bind bindFor(ActorGroup g, unsigned model) { const auto& b = bindOf(g, model); Bind j; for (size_t i = 0; i < 19; i++) j[i] = b[i]; return j; }

// Rigid mesh skinned to one bone.
MeshData rigidOn(MeshData m, int bone) { MeshData out; appendRigid(out, m, bone); out.computeBounds(); return out; }

// Unit strap/rope along +x (0..1); thickness in model units.
MeshData strap(float r, V3 color, uint8_t mat) {
    MeshData m; std::vector<V3> pts; for (int k = 0; k <= 6; k++) pts.push_back({k / 6.f, 0, 0});
    m.tube(pts, std::vector<float>(pts.size(), r), P(color, mat), 6); return m;
}

Outfit kid(V3 coat, V3 hat, V3 pants, Hat hk, uint32_t seed) {
    Outfit o; o.coat = coat; o.hat = hat; o.hatTrim = hat * .8f; o.pompom = rgb(0xf3efe6); o.trousers = pants; o.hatKind = hk;
    o.mittens = hat; o.scarf = rgb(0xf3efe6); o.scarf2 = hat; o.boots = rgb(0x4a3020); o.seed = seed; o.coatButtons = false; return o;
}

MeshData human(ActorGroup g, unsigned model, Body body, const Outfit& o, Style s) {
    Bind j = bindFor(g, model); return buildHuman(body, o, s, &j).mesh;
}

// ------------------------------------------------------------------ cast (town) people
MeshData castPerson(unsigned id, Style s, unsigned variant) {
    const ActorGroup G = ActorGroup::Cast;
    switch (id) {
    case 0: {  // girl (snowball fighter): natural holly-red winter parka with cream fur trim, festive scarf & mittens
        Outfit o = kid(rgb(0xa21c26), rgb(0xb81d26), rgb(0x3a3e48), Hat::Bobble, 11);
        o.coatStyle = CoatStyle::ParkaFurTrim; o.coatTrim = rgb(0xebe4d6); o.lower = Lower::SnowPants;
        o.scarfOn = true; o.scarf = rgb(0x1f5e36); o.scarf2 = rgb(0xf2ece0); o.mittens = rgb(0x1f5e36);
        o.hair = rgb(0x7a4a26); o.hairStyle = HairStyle::Ponytail; return human(G, id, Body::ChildA, o, s);
    }
    case 1: {  // boy (snowball fighter): natural spruce-green quilted winter parka with fur collar, crimson scarf & mittens
        Outfit o = kid(rgb(0x1e5636), rgb(0x1a4c30), rgb(0x363a42), Hat::Beanie, 12);
        o.coatStyle = CoatStyle::QuiltedPuffer; o.coatTrim = rgb(0xe6dfd2); o.lower = Lower::SnowPants;
        o.scarfOn = true; o.scarf = rgb(0xb21e28); o.scarf2 = rgb(0xf2ece0); o.mittens = rgb(0xb21e28);
        o.skin = rgb(0x9a6a48); o.hair = rgb(0x1c1410); o.hatTrim = rgb(0xe0b84a); return human(G, id, Body::ChildB, o, s);
    }
    case 2: {  // Santa
        Outfit o; o.coat = rgb(0xb3121b); o.coatTrim = rgb(0xf6f3ee); o.hatKind = Hat::Santa; o.hat = rgb(0xb3121b); o.beard = true; o.coatLong = true;
        o.belt = true; o.scarfOn = false; o.mittens = rgb(0x1c1a19); o.boots = rgb(0x161312); o.trousers = rgb(0xb3121b); o.hair = rgb(0xf4f2ee);
        o.skin = rgb(0xf0c4a8); o.eyes = rgb(0x3d5f86); o.seed = 2; return human(G, id, Body::AdultM, o, s);
    }
    case 3: {  // Mary
        Outfit o; o.lower = Lower::Dress; o.coat = rgb(0x2f5d9a); o.hat = rgb(0xe9e4d8); o.hatKind = Hat::Headscarf; o.scarfOn = false;
        o.mittensOn = false; o.coatButtons = false; o.boots = rgb(0x5a4030); o.hair = rgb(0x3a2418); o.seed = 3; return human(G, id, Body::Woman, o, s);
    }
    case 4: {  // Joseph
        Outfit o; o.lower = Lower::Robe; o.coat = rgb(0x7a5a3a); o.hat = rgb(0xb9a27a); o.hatKind = Hat::Headscarf; o.scarfOn = false;
        o.mittensOn = false; o.coatButtons = false; o.boots = rgb(0x4a3424); o.hair = rgb(0x3b2a1e); o.beard = false; o.belt = true; o.seed = 4;
        return human(G, id, Body::Joseph, o, s);
    }
    case 5: {  // child with lantern / parcel courier child: festive evergreen duffel coat with wooden toggles
        Outfit o = kid(rgb(0x1d5d58), rgb(0xd9962a), rgb(0x34405a), Hat::Bobble, 15);
        o.coatStyle = CoatStyle::DuffelToggle; o.scarf = rgb(0xb8222a); o.scarf2 = rgb(0xf3efe6);
        o.hair = rgb(0x5a3a22); return human(G, id, Body::ChildA, o, s);
    }
    case 6: {  // courier / lantern keeper adult: rich burgundy-and-pine holiday tartan wool overcoat
        Outfit o; o.coat = rgb(0x6e2028); o.coatStyle = CoatStyle::PlaidWool; o.coatLong = true;
        o.patternCol2 = rgb(0x1c4a32); o.patternCol3 = rgb(0xdcb448);
        o.hat = rgb(0x5a3e28); o.hatTrim = rgb(0x4a3020); o.hatKind = Hat::Beanie; o.scarf = rgb(0x1f5e36);
        o.scarf2 = rgb(0xe8dcc6); o.trousers = rgb(0x2e2c2a); o.mittens = rgb(0x5a3e28); o.hair = rgb(0x4a3020); o.seed = 6;
        return human(G, id, Body::AdultM, o, s);
    }
    case 7: { Bind j = bindFor(G, 7); return buildClaudia(s, 0, &j, variant).mesh; }   // variant: her streak (claudiaStreak)
    case 8: {  // short child (peek): festive ugly Christmas sweater with trees & snowflakes
        Outfit o = kid(rgb(0x7a1c38), rgb(0xd65a84), rgb(0x2c2e3a), Hat::Bobble, 18);
        o.sweater = true; o.sweaterPattern = SweaterPattern::SnowflakesTrees;
        o.patternCol1 = rgb(0xf4efe2); o.patternCol2 = rgb(0x1f723a); o.patternCol3 = rgb(0xeec042);
        o.scarf = rgb(0xf3efe6); o.scarf2 = rgb(0xd65a84); o.hair = rgb(0xc49a5a); return human(G, id, Body::ChildB, o, s);
    }
    case 22: case 23: case 24: {  // Magi
        const uint32_t robes[] = {0x5b2a7a, 0x1f5a4a, 0x8a1f2a}, trims[] = {0xe0b84a, 0xe0c060, 0xe8c454};
        Outfit o; o.lower = Lower::Robe; o.coat = rgb(robes[id - 22]); o.coatTrim = rgb(trims[id - 22]); o.hat = rgb(trims[id - 22]);
        o.hatKind = id == 23 ? Hat::Turban : Hat::Crown; o.scarfOn = false; o.mittensOn = false; o.coatButtons = false; o.belt = true;
        o.skin = id == 24 ? rgb(0x7a5038) : id == 23 ? rgb(0xc49470) : rgb(0xe8c0a0); o.hair = rgb(0x2a2018); o.beard = id == 22;
        o.seed = id; Body b = id == 22 ? Body::Magus : Body::AdultM;
        MeshData m = human(G, id, b, o, s);
        if (o.hatKind == Hat::Crown) {
            Bind j = bindFor(G, id); float hs = (j[HEAD].y - j[LSOLE].y) / 1.54f;
            float hk = s == Style::Storybook ? 1.26f : 1.1f;
            V3 top = j[HEAD] + V3{0, (.072f + .104f * hk * 1.55f) * hs, .01f * hs};
            MeshData cr; cr.cylinder(M4::translate(top + V3{0, -.03f * hs, 0}), .085f * hs * hk, .09f * hs * hk, .05f * hs, P(rgb(0xe0b84a), M_GOLD), 20, false);
            for (int k = 0; k < 7; k++) { float a = TAU * k / 7; cr.cone(M4::translate(top + V3{std::cos(a) * .087f * hs * hk, .02f * hs, std::sin(a) * .087f * hs * hk}), .016f * hs, .05f * hs, P(rgb(0xe0b84a), M_GOLD), 6);
                cr.sphere(M4::trs(top + V3{std::cos(a) * .092f * hs * hk, 0, std::sin(a) * .092f * hs * hk}, {}, V3{1, 1, 1} * (.008f * hs)), P(k & 1 ? rgb(0xc4161c) : rgb(0x1f6ac4), M_GLASSORN), 6, 4); }
            appendRigid(m, cr, HEAD);
        }
        return m;
    }
    case 36: case 37: case 38: {  // Downhill skiers: alpine ski jackets, baggy snow pants, built-in skis & poles
        Outfit o;
        const bool child = (id == 38);
        const bool woman = (id == 37);
        o.coatStyle = id == 36 ? CoatStyle::Snowmobile : CoatStyle::ParkaFurTrim;
        o.coat = id == 36 ? rgb(0xc21a20) : id == 37 ? rgb(0x1e5698) : rgb(0x1f6e3c);
        o.coatTrim = rgb(0xf2efe6);
        o.lower = Lower::SnowPants; o.baggySnowPants = true;
        o.trousers = id == 36 ? rgb(0x181a20) : id == 37 ? rgb(0x222634) : rgb(0x20242c);
        o.hatKind = Hat::Bobble; o.hat = id == 36 ? rgb(0x1b1d22) : id == 37 ? rgb(0xc8202e) : rgb(0xe6b432);
        o.hatTrim = rgb(0xf2efe6); o.pompom = rgb(0xf4f1ea);
        o.skiGoggles = false;
        o.scarfOn = !child; o.scarf = rgb(0xf2efe6); o.scarf2 = o.coat;
        o.mittensOn = true; o.mittens = rgb(0x1b1c20); o.boots = rgb(0x1e2026);
        o.coatButtons = false; o.seed = 360u + id;
        Body b = child ? Body::ChildA : woman ? Body::Woman : Body::AdultM;
        Bind j = bindFor(G, id);
        MeshData mesh = buildHuman(b, o, s, &j).mesh;
        const float hs = (j[HEAD].y - j[LSOLE].y) / 1.54f;
        const V3 skiCol = id == 36 ? rgb(0xb81a20) : id == 37 ? rgb(0x2278c4) : rgb(0xe0a828);
        // Carving alpine skis rigid to LANKLE / RANKLE with upturned front tips and ski bindings!
        for (int k = 0; k < 2; k++) {
            V3 sole = j[size_t(17 + k)];
            float len = child ? .62f : .84f;
            MeshData ski;
            ski.roundBox(M4::translate({sole.x, sole.y + .014f, sole.z + .04f}), {.054f * hs, .012f, len}, .008f, P(skiCol, M_GLOSSY), 2);
            ski.roundBox(M4::trs({sole.x, sole.y + .055f, sole.z + .04f + len + .06f}, Q::rx(-.52f)), {.050f * hs, .010f, .10f}, .007f, P(skiCol, M_GLOSSY), 2);
            ski.roundBox(M4::translate({sole.x, sole.y + .034f, sole.z}), {.046f * hs, .018f, .14f * hs}, .006f, P(rgb(0x1a1c20), M_METAL), 1);
            appendRigid(mesh, ski, k ? RANKLE : LANKLE);
        }
        // Ski poles held in LWRIST / RWRIST extending backward-downward with snow baskets.
        for (int k = 0; k < 2; k++) {
            int wr = k ? RWRIST : LWRIST;
            V3 w = j[size_t(wr)];
            V3 tip = w + V3{k ? -.14f : .14f, -.72f * hs, -.42f * hs};
            MeshData pole;
            pole.tube({w + V3{0, .06f * hs, .04f * hs}, tip}, {.011f, .007f}, P(rgb(0xd4d8e0), M_STEEL), 6);
            pole.cylinder(M4::trs(mix(w, tip, .90f), fromTo({0, 1, 0}, normalize(tip - w))), .042f, .042f, .008f, P(rgb(0x1c1e22), M_PAINT), 10);
            appendRigid(mesh, pole, wr);
        }
        mesh.computeBounds(); return mesh;
    }
    default: return {};
    }
}

// ------------------------------------------------------------------ village people
MeshData villagePerson(unsigned id, Style s) {
    const ActorGroup G = ActorGroup::Village;
    switch (id) {
    case 26: {  // Clerk (market stall keeper): ugly Christmas holly-and-bells sweater under cream apron
        Outfit o; o.coat = rgb(0x1e4e34); o.sweater = true; o.sweaterPattern = SweaterPattern::HollyBells;
        o.patternCol1 = rgb(0xf4efe2); o.patternCol2 = rgb(0x2c8a48); o.patternCol3 = rgb(0xebb83a);
        o.apron = true; o.apronColor = rgb(0xefe6d6); o.hatKind = Hat::Beanie; o.hat = rgb(0xb81c24);
        o.hatTrim = rgb(0xe8dcc6); o.scarf = rgb(0xb81c24); o.trousers = rgb(0x34302c); o.seed = 26; return human(G, id, Body::Woman, o, s);
    }
    case 27: {  // DriverActor: WP1-style railroad engineer / cutter driver in navy winter jacket, striped cap & red scarf
        Outfit o; o.coat = rgb(0x223856); o.coatStyle = CoatStyle::DuffelToggle; o.coatLong = true;
        o.hatKind = Hat::Beanie; o.hat = rgb(0x284874); o.hatTrim = rgb(0xe4e8f0); o.scarf = rgb(0xc81c28);
        o.scarf2 = rgb(0xf4ece0); o.trousers = rgb(0x242834); o.mittens = rgb(0x3a2a20); o.beard = false; o.seed = 27; return human(G, id, Body::AdultM, o, s);
    }
    case 28: {  // Guest: shopper / sled puller in rich crimson fur-trimmed winter parka
        Outfit o; o.coat = rgb(0x9a1e2a); o.coatStyle = CoatStyle::ParkaFurTrim; o.coatTrim = rgb(0xeee6d8); o.coatLong = true;
        o.hatKind = Hat::Bobble; o.hat = rgb(0x1f5e36); o.pompom = rgb(0xf2efe6); o.scarf = rgb(0xf2efe6);
        o.scarf2 = rgb(0x1f5e36); o.trousers = rgb(0x2b303a); o.hairStyle = HairStyle::Long; o.hair = rgb(0x6a4026); o.seed = 28; return human(G, id, Body::Woman, o, s);
    }
    case 29: {  // Child (village): festive Nordic fair-isle ugly Christmas sweater
        Outfit o = kid(rgb(0x20487a), rgb(0xc81e28), rgb(0x363230), Hat::Bobble, 29);
        o.sweater = true; o.sweaterPattern = SweaterPattern::FairIsleReindeer;
        o.patternCol1 = rgb(0xf4efe2); o.patternCol2 = rgb(0xc81e28); o.patternCol3 = rgb(0xeec042);
        o.scarf = rgb(0xc8202e); return human(G, id, Body::ChildA, o, s);
    }
    case 34: {  // PineBuyer (Clerk rig): holiday pine-green & red tartan wool winter coat
        Outfit o; o.coat = rgb(0x205236); o.coatStyle = CoatStyle::PlaidWool; o.coatLong = true;
        o.patternCol2 = rgb(0x9e1c24); o.patternCol3 = rgb(0xe6be48);
        o.hatKind = Hat::Beanie; o.hat = rgb(0xe8dcc6); o.hatTrim = rgb(0x9e1c24); o.scarf = rgb(0x9e1c24);
        o.trousers = rgb(0x302c32); o.seed = 34; return human(G, id, Body::Woman, o, s);
    }
    case 35: {  // TrailHanger (Wreath hanger): red snowmobile coat, baggy black snow pants, warm winter beanie
        Outfit o; o.coat = rgb(0xc81818); o.coatStyle = CoatStyle::Snowmobile; o.coatButtons = false;
        o.hatKind = Hat::Beanie; o.hat = rgb(0x224834); o.hatTrim = rgb(0xefe8da); o.scarfOn = false;
        o.lower = Lower::SnowPants; o.baggySnowPants = true; o.trousers = rgb(0x141518);
        o.skiGoggles = false;
        o.mittensOn = true; o.mittens = rgb(0x18191c); o.boots = rgb(0x222020); o.seed = 35; return human(G, id, Body::AdultM, o, s);
    }
    default: return {};
    }
}

// ------------------------------------------------------------------ cast props
MeshData castProp(unsigned id, Style s, unsigned bodyModel) {
    switch (id) {
    case 9: { MeshData m; m.sphere(M4::scale({.064f, .064f, .064f}), P({.95f, .96f, .98f}, M_SNOW), 14, 10); return rigidOn(m, 0); }
    case 10: {  // lantern: handle ring at the origin, body hanging below
        MeshData lt = lantern(s); MeshData m; m.append(lt, M4::translate({0, -.39f, 0})); return rigidOn(m, 0);
    }
    case 11: {  // crib/manger with the infant (bone 1 breathes, bone 2 head turns)
        MeshData out; MeshData mg = manger(s); appendRigid(out, mg, 0);
        MeshData baby; baby.sphere(M4::trs({0, .47f, .01f}, {}, {.17f, .07f, .09f}), P(rgb(0xf2efe6), M_COTTON), 16, 10);
        appendRigid(out, baby, 1);
        MeshData head; head.sphere(M4::trs({.145f, .504f, .011f}, {}, {.055f, .05f, .05f}), P(rgb(0xf0c8a8), M_SKIN), 14, 10);
        head.sphere(M4::trs({.14f, .53f, .011f}, {}, {.045f, .03f, .045f}), P(rgb(0xf2efe6), M_COTTON), 10, 6);
        appendRigid(out, head, 2);
        out.computeBounds(); return out;
    }
    case 12: { MeshData m = nativityShelter(s); return rigidOn(m, 0); }
    case 13: {  // sheep faces +x in the original rig; buildBeast builds facing +z then rotates back to +x
        Bind up = bindFor(ActorGroup::Cast, 13), j{};
        for (size_t i = 0; i < 19; i++) j[i] = {-up[i].z, up[i].y, up[i].x};
        // cast_bind.inc leaves joints[13][0], [15], [16] at origin while sheep.hpp pivots bone 0 at (0, 0.34, 0).
        j[0]  = {0.f, .34f, 0.f};
        j[15] = j[2];
        j[16] = {0.f, .395f, -.255f};
        BeastLook look; auto mm = buildBeast(Beast::Lamb, look, s, &j).mesh;
        M4 back = M4::rotate(Q::ry(PI / 2));
        MeshData out; out.append(mm, back); out.computeBounds(); return out;
    }
    case 14: {  // animated snowman (plate 4): bone 0 body/buttons/scarf, 1/2 twig arms, 3 articulated head/hat/eyes/nose,
                // bones 4..10 mouth coal pieces (9 small pieces, flat at rest -> random smile), 11/12 blinking eyelids
        const bool mn = s == Style::Miniature;
        const float r0 = .42f, r1 = .31f, r2 = .22f;
        const float y0 = r0 * .85f, y1 = y0 + r0 * .8f + r1 * .75f, y2 = y1 + r1 * .8f + r2 * .8f;
        const Paint snowP = P({.93f, .95f, .98f}, M_SNOW), coalP = P(rgb(0x141414), M_GLOSSY);
        const V3 scarfCol = rgb(0xc8202e);
        MeshData out;
        // Bone 0: lower & middle snowballs, 3 coal buttons, red knit scarf + tail.
        MeshData body;
        body.sphere(M4::trs({0, y0, 0}, {}, {r0, r0 * .92f, r0}), snowP, 28, 16);
        body.sphere(M4::trs({0, y1, 0}, {}, {r1, r1 * .95f, r1}), snowP, 24, 14);
        for (int q = 0; q < 3; q++)
            body.sphere(M4::trs({0, y1 + r1 * (.45f - q * .4f), r1 * .96f}, {}, V3{1, 1, 1} * (r1 * .09f)), coalP, 8, 6);
        body.torus(M4::translate({0, y1 + r1 * .78f, 0}), r1 * .72f, r1 * .16f, P(scarfCol, M_KNIT), 20, 8);
        body.roundBox(M4::trs({r1 * .5f, y1 + r1 * .3f, r1 * .75f}, Q::rz(.2f)), {r1 * .14f, r1 * .4f, r1 * .05f}, r1 * .04f, P(scarfCol, M_KNIT), 2);
        appendRigid(out, body, 0);
        // Bones 1 & 2: animated twig arms.
        for (int k = 0; k < 2; k++) {
            float side = k ? 1.f : -1.f; V3 a{side * .24f, .98f, .02f}, b = a + V3{side * .4f, .26f, .05f};
            MeshData arm; arm.tube({a, mix(a, b, .5f) + V3{0, .03f, 0}, b}, {.02f, .016f, .01f}, P(rgb(0x4a3526), M_BARK), 5);
            V3 c = mix(a, b, .7f); arm.tube({c, c + V3{side * .08f, .12f, 0}}, {.01f, .006f}, P(rgb(0x4a3526), M_BARK), 4);
            appendRigid(out, arm, 1 + k);
        }
        // Bone 3: articulated head snowball, top hat, textured carrot nose, rosy cheek dimples & glossy coal eyes!
        MeshData head;
        head.sphere(M4::trs({0, y2, 0}, {}, {r2, r2, r2}), snowP, 24, 16);
        for (int sd = -1; sd <= 1; sd += 2) {
            // Subtle snow brow ridge + glossy faceted coal eye.
            head.sphere(M4::trs({sd * r2 * .36f, y2 + r2 * .35f, r2 * .84f}, {}, {r2 * .14f, r2 * .05f, r2 * .07f}), snowP, 8, 6);
            head.sphere(M4::trs({sd * r2 * .36f, y2 + r2 * .23f, r2 * .90f}, {}, V3{1, 1, 1} * (r2 * (mn ? .105f : .122f))), coalP, 10, 8);
            head.sphere(M4::trs({sd * r2 * .36f - .005f, y2 + r2 * .26f, r2 * 1.00f}, {}, V3{1, 1, 1} * .005f), P({3, 3, 3}, M_LAMP), 6, 4);
            // Rosy winter cheek blush.
            head.sphere(M4::trs({sd * r2 * .56f, y2 - r2 * .05f, r2 * .79f}, {}, {r2 * .14f, r2 * .09f, r2 * .06f}), P(rgb(0xf0b8b8), M_SNOW), 8, 6);
        }
        head.cone(M4::trs({0, y2, r2 * .91f}, Q::rx(PI / 2)), r2 * .125f, r2 * (mn ? .75f : .92f), P(rgb(0xe8701a), M_PAINT), 12);
        // Top hat + crimson band.
        head.cylinder(M4::translate({0, y2 + r2 * .80f, 0}), r2 * 1.16f, r2 * 1.16f, r2 * .08f, P(rgb(0x1a1a1c), M_CLOTH), 20);
        head.cylinder(M4::translate({0, y2 + r2 * .85f, 0}), r2 * .72f, r2 * .70f, r2 * .90f, P(rgb(0x1a1a1c), M_CLOTH), 20);
        head.cylinder(M4::translate({0, y2 + r2 * 1.00f, 0}), r2 * .735f, r2 * .735f, r2 * .14f, P(rgb(0xb3121b), M_CLOTH), 20, false);
        appendRigid(out, head, 3);
        // Bones 4..10: 9 small faceted coal pieces forming a FLAT mouth at rest (choreo.cpp smoothly curves them up
        // into a random smile while carrying them with head bone 3!).
        for (int q = 0; q < 9; q++) {
            float u = (q / 8.f) * 2.f - 1.f; // -1..+1 across mouth
            float ang = u * .56f;
            float mx = std::sin(ang) * r2 * .66f;
            float my = y2 - r2 * .31f;       // flat horizontal resting mouth!
            float mz = std::cos(ang) * r2 * .93f;
            int bone = 4 + std::min(6, int(std::lround((q / 8.f) * 6.f)));
            MeshData coal;
            float cr = r2 * (.052f + .008f * ((q * 7) % 3));
            coal.sphere(M4::trs({mx, my, mz}, Q::ry(q * .7f), {cr * 1.15f, cr * .92f, cr * .88f}), coalP, 7, 5);
            appendRigid(out, coal, bone);
        }
        // Bones 11 & 12: sculpted blinking snow eyelids centered over each coal eye.
        for (int k = 0; k < 2; k++) {
            float sd = k ? 1.f : -1.f;
            MeshData lid;
            lid.sphere(M4::trs({sd * r2 * .36f, y2 + r2 * .23f, r2 * .94f}, {}, {r2 * .145f, r2 * .145f, r2 * .09f}), snowP, 10, 8);
            appendRigid(out, lid, 11 + k);
        }
        out.computeBounds(); return out;
    }
    case 15: { MeshData m = santaSleigh(s); MeshData r; r.append(m, M4::rotate(Q::ry(PI / 2))); return rigidOn(r, 0); }
    case 16: { MeshData m = giftBox(s, {.16f, .1f, .13f}, rgb(0x2f7a3c), rgb(0xc8202e)); MeshData r; r.append(m, M4::translate({0, -.04f, 0})); return rigidOn(r, 0); }
    case 17: {  // shepherd's crook staff standing on the ground
        MeshData m; std::vector<V3> pts; for (int k = 0; k <= 8; k++) pts.push_back({0, 1.55f * k / 8, 0});
        for (int k = 1; k <= 6; k++) { float a = PI * k / 6; pts.push_back({.08f * (1 - std::cos(a)), 1.55f + .08f * std::sin(a), 0}); }
        m.tube(pts, std::vector<float>(pts.size(), .018f), P(rgb(0x6b4a30), M_WOOD), 6); return rigidOn(m, 0);
    }
    case 19: case 20: {  // skate runners on the reference child's soles (blade edge 3.8 cm below the boot)
        Bind j = bindFor(ActorGroup::Cast, id - 19);
        MeshData out;
        for (int k = 0; k < 2; k++) {
            V3 sole = j[size_t(17 + k)]; MeshData b;
            b.roundBox(M4::translate({sole.x, sole.y - .02f, sole.z - .01f}), {.0025f, .018f, .12f}, .002f, P(rgb(0xd6dbe0), M_STEEL), 2);
            for (int q = -1; q <= 1; q += 2) b.cylinder(M4::translate({sole.x, sole.y - .03f, sole.z - .01f + q * .065f}), .006f, .006f, .03f, P(rgb(0xb8bec4), M_STEEL), 6);
            appendRigid(out, b, k ? 11 : 5);
        }
        out.computeBounds(); return out;
    }
    case 21: {  // market decoration: lit tree in a planter tub
        MeshData m; m.cylinder(M4{}, .3f, .36f, .4f, P(rgb(0x7a4a2a), M_WOOD), 16);
        m.cylinder(M4::translate({0, .4f, 0}), .31f, .31f, .03f, P({.93f, .95f, .98f}, M_SNOW), 16);
        MeshData t = spruce(s, 21, 1.5f, .4f, 0, true); m.append(t, M4::translate({0, .4f, 0}));
        MeshData st = star(s, .09f); m.append(st, M4::translate({0, 1.95f, 0}));
        return rigidOn(m, 0);
    }
    case 25: case 26: case 27: {  // the Magi's gifts
        MeshData m;
        if (id == 25) { m = giftBox(s, {.11f, .07f, .08f}, rgb(0xd9b13b), rgb(0x8a1f2a)); for (auto& v : m.v) if (v.c[3] == M_PAINT) v.c[3] = M_GOLD; }
        else if (id == 26) m.lathe(M4{}, {{.0f, 0}, {.07f, .01f}, {.08f, .08f}, {.04f, .14f}, {.05f, .17f}, {.0f, .18f}}, P(rgb(0xb8b8c8), M_METAL), 16);
        else { m.lathe(M4{}, {{.0f, 0}, {.06f, .0f}, {.09f, .06f}, {.06f, .12f}, {.0f, .13f}}, P(rgb(0x6a3a1a), M_GLOSSY), 16); m.sphere(M4::trs({0, .15f, 0}, {}, V3{1, 1, 1} * .025f), P(rgb(0xe0b84a), M_GOLD), 8, 6); }
        return rigidOn(m, 0);
    }
    case 28: case 29: { Bind j = bindFor(ActorGroup::Cast, 7); return buildClaudia(s, id == 28 ? 1 : 2, &j).mesh; }
    case 30: {  // Lantern Village snowman pieces: bones 0..2 are strictly PLAIN snowballs while rolled & stacked!
                // Bone 3: top hat; 4..5: twig arms; 6: green garland/scarf; 7..9: 3 coal buttons;
                // 10: carrot nose; 11: coal eyes; 12: 9-piece small coal smile (all placed by kids AFTER stacking!).
        const V3 pins[] = {{0, .39f, 0}, {0, .89f, 0}, {0, 1.32f, 0}, {0, 1.535f, 0}, {.25f, .98f, .02f}, {-.25f, .98f, .02f}};
        const float radii[] = {.44f, .345f, .248f};
        const Paint coalP = P(rgb(0x141414), M_GLOSSY);
        MeshData out;
        // Plain snowballs on bones 0, 1, 2 (zero decorations while rolled!).
        for (int k = 0; k < 3; k++) {
            MeshData b; b.sphere(M4::trs(pins[k], {}, V3{1, .96f, 1} * radii[k]), P({.94f, .95f, .98f}, M_SNOW), 28, 16);
            appendRigid(out, b, k);
        }
        // Bone 3: top hat.
        MeshData hat; hat.cylinder(M4::translate(pins[3] + V3{0, -.03f, 0}), .29f, .29f, .025f, P(rgb(0x1a1a1c), M_CLOTH), 20);
        hat.cylinder(M4::translate(pins[3] + V3{0, -.02f, 0}), .18f, .17f, .24f, P(rgb(0x1a1a1c), M_CLOTH), 20);
        hat.cylinder(M4::translate(pins[3] + V3{0, .01f, 0}), .182f, .182f, .04f, P(rgb(0xb3121b), M_CLOTH), 20, false);
        appendRigid(out, hat, 3);
        // Bones 4 & 5: twig arms.
        for (int k = 0; k < 2; k++) {
            float sd = k ? -1.f : 1.f; V3 a = pins[4 + k], b = a + V3{sd * .5f, .3f, .05f};
            MeshData arm; arm.tube({a, mix(a, b, .5f) + V3{0, .04f, 0}, b}, {.024f, .018f, .01f}, P(rgb(0x4a3526), M_BARK), 5);
            V3 c = mix(a, b, .72f); arm.tube({c, c + V3{sd * .1f, .14f, 0}}, {.012f, .006f}, P(rgb(0x4a3526), M_BARK), 4);
            appendRigid(out, arm, 4 + k);
        }
        // Bone 6: festive green garland / knit scarf wrap around the neck (placed after head & torso are stacked).
        {
            MeshData gar;
            gar.torus(M4::translate(pins[1] + V3{0, .28f, 0}), .22f, .052f, P(rgb(0x266a38), M_NEEDLES), 24, 10);
            gar.roundBox(M4::trs(pins[1] + V3{.14f, .12f, .23f}, Q::rz(.18f)), {.042f, .13f, .018f}, .012f, P(rgb(0x266a38), M_KNIT), 2);
            // Tiny festive red berries dotted around the green garland.
            for (int k = 0; k < 8; k++) {
                float a = TAU * k / 8.f;
                gar.sphere(M4::trs(pins[1] + V3{std::cos(a) * .255f, .28f, std::sin(a) * .255f}, {}, V3{1, 1, 1} * .018f), P(rgb(0xc81c24), M_GLOSSY), 6, 4);
            }
            appendRigid(out, gar, 6);
        }
        // Bones 7, 8, 9: three individual coal buttons placed onto the torso.
        for (int q = 0; q < 3; q++) {
            MeshData btn;
            btn.sphere(M4::trs(pins[1] + V3{0, .12f - q * .12f, radii[1] * .97f}, {}, V3{1, 1, 1} * .030f), coalP, 8, 6);
            appendRigid(out, btn, 7 + q);
        }
        // Bone 10: carrot nose.
        {
            MeshData nose;
            nose.cone(M4::trs(pins[2] + V3{0, 0, radii[2] * .90f}, Q::rx(PI / 2)), .030f, .20f, P(rgb(0xe8701a), M_PAINT), 10);
            appendRigid(out, nose, 10);
        }
        // Bone 11: coal eyes.
        {
            MeshData eyes;
            for (int sd = -1; sd <= 1; sd += 2)
                eyes.sphere(M4::trs(pins[2] + V3{sd * .082f, .062f, radii[2] * .92f}, {}, V3{1, 1, 1} * .028f), coalP, 8, 6);
            appendRigid(out, eyes, 11);
        }
        // Bone 12: flat resting coal mouth (before the Magic Hat brings him to life — Item 6.2).
        {
            MeshData restMouth;
            for (int q = 0; q < 7; q++) {
                float a = ((q / 6.f) * 2.f - 1.f) * .42f;
                restMouth.sphere(M4::trs(pins[2] + V3{std::sin(a) * .13f, -.080f, std::cos(a) * radii[2] * .91f}, {}, V3{1, 1, 1} * .0135f), coalP, 6, 4);
            }
            appendRigid(out, restMouth, 12);
        }
        // Bone 13: joyful curved coal smile (activates the moment the Magic Hat is placed last!).
        {
            MeshData smileMouth;
            for (int q = 0; q < 9; q++) {
                float a = ((q / 8.f) * 2.f - 1.f) * .58f;
                smileMouth.sphere(M4::trs(pins[2] + V3{std::sin(a) * .148f, -.092f + a * a * .115f, std::cos(a) * radii[2] * .91f}, {}, V3{1, 1, 1} * .0145f), coalP, 6, 4);
            }
            appendRigid(out, smileMouth, 13);
        }
        // Bone 14: snowy eyelid hoods for happy awakening blinks once the Magic Hat is seated.
        {
            MeshData lids;
            for (int sd = -1; sd <= 1; sd += 2)
                lids.sphere(M4::trs(pins[2] + V3{sd * .082f, .062f + .034f, radii[2] * .935f}, {}, {.034f, .026f, .028f}), P({.93f, .95f, .98f}, M_SNOW), 8, 6);
            appendRigid(out, lids, 14);
        }
        out.computeBounds(); return out;
    }
    case 31: {  // Realistic Nativity Donkey (Beast::Donkey, faces +z)
        Bind j = beastBind(Beast::Donkey);
        BeastLook look; return buildBeast(Beast::Donkey, look, s, &j).mesh;
    }
    case 32: case 33: {  // Holiday shopping bags carried by town shoppers (handle grip at origin, hangs down -y)
        bool green = (id == 33);
        V3 bagCol = green ? rgb(0x1f5e36) : rgb(0xb41c24);
        V3 tissue = green ? rgb(0xf0d268) : rgb(0xf6f3ec);
        V3 trim = green ? rgb(0xe4b842) : rgb(0x20683c);
        MeshData m;
        m.roundBox(M4::translate({0, -.24f, 0}), {.14f, .16f, .065f}, .012f, P(bagCol, M_PAINT), 2);
        m.box(M4::translate({0, -.24f, 0}), {.142f, .022f, .067f}, P(trim, M_PAINT));
        // Crinkled tissue paper tufts peeking out the top of the bag.
        for (int k = -1; k <= 1; k++)
            m.sphere(M4::trs({k * .055f, -.068f, k * .01f}, Q::rz(k * .3f), {.058f, .048f, .036f}), P(tissue, M_CLOTH), 8, 6);
        // Arched cord handles meeting the shopper's hand at y = 0.
        for (int sd = -1; sd <= 1; sd += 2) {
            std::vector<V3> h;
            for (int k = 0; k <= 8; k++) {
                float u = k / 8.f, a = PI * u;
                h.push_back({mix(-.065f, .065f, u), -.085f + .092f * std::sin(a), sd * .045f * (1.f - .6f * std::sin(a))});
            }
            m.tube(h, std::vector<float>(h.size(), .0065f), P(rgb(0xe0c068), M_CLOTH), 5);
        }
        return rigidOn(m, 0);
    }
    case 34: {  // Stacked wrapped Christmas packages carried by exiting town shoppers
        MeshData m;
        m.append(giftBox(s, {.17f, .10f, .14f}, rgb(0x1e643a), rgb(0xe4b842)), M4::translate({0, 0, 0}));
        m.append(giftBox(s, {.13f, .085f, .11f}, rgb(0xb81c24), rgb(0xf4efe2)), M4::trs({.01f, .185f, -.005f}, Q::ry(.28f)));
        return rigidOn(m, 0);
    }
    case 39: {  // Santa's Workshop prop: handcrafted wooden rocking horse (base y=0)
        MeshData m;
        const V3 wood = rgb(0xa87242), red = rgb(0xb81e24), dark = rgb(0x281c14);
        // Twin curved wooden rockers.
        for (int sd = -1; sd <= 1; sd += 2) {
            std::vector<V3> rk;
            for (int k = 0; k <= 12; k++) {
                float u = (k / 12.f) * 2.f - 1.f;
                rk.push_back({u * .44f, .022f + .11f * u * u, sd * .11f});
            }
            m.tube(rk, std::vector<float>(rk.size(), .018f), P(red, M_PAINT), 6);
            // Four splayed legs from rockers to barrel.
            m.tube({{-.22f, .06f, sd * .11f}, {-.16f, .34f, sd * .08f}}, {.022f, .026f}, P(wood, M_WOOD), 6);
            m.tube({{ .22f, .06f, sd * .11f}, { .16f, .34f, sd * .08f}}, {.022f, .026f}, P(wood, M_WOOD), 6);
        }
        // Carved wooden horse torso, saddle, arched neck, head, ears & tail.
        m.roundBox(M4::translate({0, .37f, 0}), {.22f, .10f, .09f}, .06f, P(wood, M_WOOD), 2);
        m.roundBox(M4::translate({0, .44f, 0}), {.11f, .035f, .10f}, .02f, P(red, M_PAINT), 2);
        m.tube({{.15f, .40f, 0}, {.26f, .58f, 0}, {.37f, .50f, 0}}, {.068f, .052f, .036f}, P(wood, M_WOOD), 8);
        for (int sd = -1; sd <= 1; sd += 2)
            m.cone(M4::translate({.24f, .62f, sd * .032f}), .018f, .065f, P(wood, M_WOOD), 6);
        m.tube({{-.22f, .39f, 0}, {-.32f, .24f, 0}}, {.025f, .014f}, P(dark, M_HAIR), 6);
        return rigidOn(m, 0);
    }
    case 40: {  // Santa's Workshop prop: handcrafted wooden toy steam train engine
        MeshData m;
        const V3 red = rgb(0xc01e24), green = rgb(0x1f6838), gold = rgb(0xe4b83c), black = rgb(0x1c1c20);
        m.roundBox(M4::translate({0, .06f, 0}), {.24f, .03f, .10f}, .01f, P(black, M_PAINT), 1);
        m.cylinder(M4::trs({-.06f, .15f, 0}, Q::rz(-PI / 2)), .075f, .075f, .26f, P(red, M_PAINT), 16);
        m.roundBox(M4::translate({-.14f, .18f, 0}), {.09f, .10f, .095f}, .015f, P(green, M_PAINT), 2);
        m.cylinder(M4::translate({.14f, .21f, 0}), .024f, .034f, .08f, P(black, M_PAINT), 10);
        m.sphere(M4::trs({.04f, .23f, 0}, {}, {.03f, .03f, .03f}), P(gold, M_GOLD), 8, 6);
        for (float x : {-.14f, 0.f, .14f}) for (int sd = -1; sd <= 1; sd += 2)
            m.cylinder(M4::trs({x, .048f, sd * .105f}, Q::rx(PI / 2)), .046f, .046f, .016f, P(gold, M_PAINT), 12);
        return rigidOn(m, 0);
    }
    case 41: {  // Santa's Workshop prop: painted wooden Nutcracker soldier
        MeshData m;
        const V3 red = rgb(0xc01c24), blue = rgb(0x1e3c78), gold = rgb(0xe6bc42), black = rgb(0x18181c), skin = rgb(0xf0c8a8);
        m.cylinder(M4{}, .075f, .075f, .025f, P(gold, M_GOLD), 14);
        for (int sd = -1; sd <= 1; sd += 2) m.cylinder(M4::translate({sd * .028f, .025f, 0}), .022f, .022f, .14f, P(blue, M_PAINT), 10);
        m.cylinder(M4::translate({0, .165f, 0}), .056f, .058f, .16f, P(red, M_PAINT), 14);
        m.cylinder(M4::translate({0, .20f, 0}), .060f, .060f, .024f, P(black, M_PAINT), 14);
        m.sphere(M4::trs({0, .37f, 0}, {}, {.052f, .054f, .052f}), P(skin, M_PAINT), 12, 8);
        m.sphere(M4::trs({0, .33f, .042f}, {}, {.038f, .038f, .022f}), P(rgb(0xf4f2ec), M_COTTON), 8, 6);
        m.cylinder(M4::translate({0, .41f, 0}), .056f, .062f, .12f, P(black, M_PAINT), 14);
        return rigidOn(m, 0);
    }
    case 42: {  // Carpenter's wooden mallet (grip at origin; handle along +y, striking head along z so rx downstroke hits squarely)
        MeshData m;
        m.cylinder(M4::translate({0, -.04f, 0}), .014f, .012f, .27f, P(rgb(0x9a6c3e), M_WOOD), 8);
        m.cylinder(M4::trs({0, .23f, -.062f}, Q::rx(PI / 2)), .040f, .040f, .124f, P(rgb(0x6e4422), M_WOOD), 14);
        for (float sz : {-.063f, .052f})
            m.cylinder(M4::trs({0, .23f, sz}, Q::rx(PI / 2)), .041f, .041f, .010f, P(rgb(0xd8ae40), M_GOLD), 14);
        return rigidOn(m, 0);
    }
    case 43: {  // Open-mouthed plush red velvet Santa toy bag with gathered gold drawstring rim & visible toys inside
        MeshData m;
        const V3 red = rgb(0xa8161e), darkIn = rgb(0x34080c), gold = rgb(0xe4ba40), cream = rgb(0xf4eee2);
        // Plump gathered velvet sack body + pleated neck collar
        m.sphere(M4::trs({0, .38f, 0}, {}, {.46f, .40f, .44f}), P(red, M_CLOTH), 20, 14);
        m.cylinder(M4::translate({0, .62f, 0}), .33f, .38f, .18f, P(red, M_CLOTH), 20);
        // Golden braided drawstring rope & tassels + plush flared velvet bag lip around open mouth (y = 0.78 m)
        m.torus(M4::translate({0, .68f, 0}), .33f, .026f, P(gold, M_GOLD), 20, 8);
        m.torus(M4::translate({0, .78f, 0}), .36f, .042f, P(cream, M_COTTON), 22, 8);
        // Dark velvet interior cavity at mouth so toys lowered into the bag visibly drop inside!
        m.cylinder(M4::translate({0, .64f, 0}), .31f, .31f, .13f, P(darkIn, M_CLOTH), 18);
        // Nestled gifts peeking from the back half of the open bag (leaving front/center mouth open for drop-offs!)
        m.append(giftBox(s, {.14f, .12f, .13f}, rgb(0x1f6e3c), rgb(0xe4b83c)), M4::trs({-.11f, .70f, -.10f}, Q::rz(.20f) * Q::ry(.4f)));
        m.append(giftBox(s, {.13f, .11f, .12f}, rgb(0x225698), rgb(0xf4efe2)), M4::trs({ .12f, .69f, -.09f}, Q::rz(-.22f) * Q::ry(-.4f)));
        return rigidOn(m, 0);
    }
    // --- Discrete Santa's Workshop toy assembly parts (Cast 44..53, base y = 0 at part bottom) ---
    case 44: {  // Train Part 1: wooden locomotive chassis, cowcatcher & axle pins
        MeshData m;
        const V3 black = rgb(0x202026), red = rgb(0xc42026), gold = rgb(0xe4b83c);
        m.roundBox(M4::translate({0, .055f, 0}), {.26f, .032f, .108f}, .010f, P(black, M_PAINT), 1);
        m.roundBox(M4::translate({.26f, .048f, 0}), {.045f, .026f, .095f}, .008f, P(red, M_PAINT), 1);
        for (float x : {-.15f, 0.f, .15f})
            m.cylinder(M4::trs({x, .046f, -.112f}, Q::rx(PI / 2)), .012f, .012f, .224f, P(gold, M_GOLD), 8);
        return rigidOn(m, 0);
    }
    case 45: {  // Train Part 2: crimson wooden boiler cylinder with brass bands & steam dome
        MeshData m;
        const V3 red = rgb(0xc81e24), gold = rgb(0xe4b83c);
        m.cylinder(M4::trs({-.06f, .082f, 0}, Q::rz(-PI / 2)), .082f, .082f, .28f, P(red, M_PAINT), 18);
        for (float bx : {-.01f, .09f, .18f})
            m.cylinder(M4::trs({bx, .082f, 0}, Q::rz(-PI / 2)), .086f, .086f, .016f, P(gold, M_GOLD), 16);
        m.sphere(M4::trs({.05f, .165f, 0}, {}, {.036f, .036f, .036f}), P(gold, M_GOLD), 10, 6);
        return rigidOn(m, 0);
    }
    case 46: {  // Train Part 3: forest-green wooden engineer cab with peaked roof & yellow window frames
        MeshData m;
        const V3 green = rgb(0x1f6e3a), gold = rgb(0xe8be40), roof = rgb(0x8e1c22);
        m.roundBox(M4::translate({0, .105f, 0}), {.095f, .105f, .102f}, .014f, P(green, M_PAINT), 2);
        m.roundBox(M4::translate({0, .218f, 0}), {.112f, .018f, .118f}, .008f, P(roof, M_PAINT), 1);
        for (int sd = -1; sd <= 1; sd += 2)
            m.box(M4::translate({0, .135f, sd * .104f}), {.055f, .045f, .006f}, P(gold, M_PAINT));
        return rigidOn(m, 0);
    }
    case 47: {  // Train Part 4: flared black smokestack funnel + brass bell
        MeshData m;
        const V3 black = rgb(0x1e1e24), gold = rgb(0xe6ba3c);
        m.cylinder(M4::translate({0, .0f, 0}), .028f, .042f, .105f, P(black, M_PAINT), 12);
        m.torus(M4::translate({0, .102f, 0}), .038f, .009f, P(gold, M_GOLD), 12, 6);
        return rigidOn(m, 0);
    }
    case 48: {  // Train Part 5: set of 6 golden spoked train wheels (snaps onto chassis axles)
        MeshData m;
        const V3 gold = rgb(0xe6bc3e), red = rgb(0xb81e24);
        for (float x : {-.15f, 0.f, .15f}) for (int sd = -1; sd <= 1; sd += 2) {
            m.cylinder(M4::trs({x, .052f, sd * .115f}, Q::rx(PI / 2)), .052f, .052f, .020f, P(gold, M_PAINT), 14);
            m.cylinder(M4::trs({x, .052f, sd * .126f}, Q::rx(PI / 2)), .020f, .020f, .008f, P(red, M_PAINT), 10);
        }
        return rigidOn(m, 0);
    }
    case 49: {  // Rocking Horse Part 1: twin curved crimson wooden rockers & crossbars
        MeshData m;
        const V3 red = rgb(0xc01e24), wood = rgb(0xa87242);
        for (int sd = -1; sd <= 1; sd += 2) {
            std::vector<V3> rk;
            for (int k = 0; k <= 12; k++) {
                float u = (k / 12.f) * 2.f - 1.f;
                rk.push_back({u * .44f, .022f + .11f * u * u, sd * .115f});
            }
            m.tube(rk, std::vector<float>(rk.size(), .020f), P(red, M_PAINT), 6);
        }
        for (float x : {-.22f, .22f})
            m.cylinder(M4::trs({x, .052f, -.115f}, Q::rx(PI / 2)), .014f, .014f, .23f, P(wood, M_WOOD), 8);
        return rigidOn(m, 0);
    }
    case 50: {  // Rocking Horse Part 2: carved oak horse torso, splayed legs & dark hair tail
        MeshData m;
        const V3 wood = rgb(0xae7846), dark = rgb(0x281c14);
        for (int sd = -1; sd <= 1; sd += 2) {
            m.tube({{-.22f, .0f, sd * .115f}, {-.16f, .29f, sd * .08f}}, {.024f, .028f}, P(wood, M_WOOD), 6);
            m.tube({{ .22f, .0f, sd * .115f}, { .16f, .29f, sd * .08f}}, {.024f, .028f}, P(wood, M_WOOD), 6);
        }
        m.roundBox(M4::translate({0, .32f, 0}), {.225f, .105f, .092f}, .062f, P(wood, M_WOOD), 2);
        m.tube({{-.22f, .34f, 0}, {-.32f, .18f, 0}}, {.026f, .014f}, P(dark, M_HAIR), 6);
        return rigidOn(m, 0);
    }
    case 51: {  // Rocking Horse Part 3: carved arched neck, head, ears & mane crest
        MeshData m;
        const V3 wood = rgb(0xae7846), dark = rgb(0x281c14);
        m.tube({{0.f, .0f, 0}, {.11f, .19f, 0}, {.23f, .11f, 0}}, {.068f, .054f, .036f}, P(wood, M_WOOD), 8);
        for (int sd = -1; sd <= 1; sd += 2)
            m.cone(M4::translate({.095f, .225f, sd * .032f}), .018f, .068f, P(wood, M_WOOD), 6);
        m.tube({{-.03f, .04f, 0}, {.07f, .21f, 0}}, {.024f, .016f}, P(dark, M_HAIR), 6);
        return rigidOn(m, 0);
    }
    case 52: {  // Rocking Horse Part 4: painted red saddle with golden trim
        MeshData m;
        m.roundBox(M4::translate({0, .025f, 0}), {.118f, .040f, .108f}, .022f, P(rgb(0xc41e26), M_PAINT), 2);
        m.roundBox(M4::translate({0, .056f, 0}), {.104f, .012f, .112f}, .006f, P(rgb(0xe8bc40), M_GOLD), 1);
        return rigidOn(m, 0);
    }
    case 53: {  // Elf painter's wooden paintbrush (grip at origin, red-tipped bristles pointing +y)
        MeshData m;
        m.cylinder(M4::translate({0, -.05f, 0}), .010f, .007f, .22f, P(rgb(0x8a582c), M_WOOD), 8);
        m.cylinder(M4::translate({0, .165f, 0}), .012f, .014f, .038f, P(rgb(0xd8b044), M_GOLD), 8);
        m.roundBox(M4::translate({0, .230f, 0}), {.018f, .032f, .007f}, .005f, P(rgb(0xc81e24), M_PAINT), 1);
        return rigidOn(m, 0);
    }
    case 54: {  // Banff Avenue animated storefront swinging door (hinge at x=0, y=0..2.18, leaf extends along +x 0..1.04)
        MeshData m;
        const V3 cedar = rgb(0x462b1c), darkCedar = rgb(0x301c12), brass = rgb(0xdcb44c), warmGlass = rgb(0xe89e48);
        // Solid cedar stiles & rails framing an upper 6-pane glazed window and lower raised timber panel.
        m.box(M4::translate({.065f, 1.09f, 0}), {.065f, 1.09f, .032f}, P(cedar, M_BENCHWOOD)); // hinge stile
        m.box(M4::translate({.975f, 1.09f, 0}), {.065f, 1.09f, .032f}, P(cedar, M_BENCHWOOD)); // latch stile
        m.box(M4::translate({.52f,  .12f, 0}), {.42f, .12f, .032f}, P(cedar, M_BENCHWOOD));    // bottom rail
        m.box(M4::translate({.52f,  .90f, 0}), {.42f, .07f, .032f}, P(cedar, M_BENCHWOOD));    // lock rail
        m.box(M4::translate({.52f, 2.11f, 0}), {.42f, .07f, .032f}, P(cedar, M_BENCHWOOD));    // top rail
        // Lower raised recessed timber panel + brass kickplate.
        m.box(M4::translate({.52f, .52f, 0}), {.40f, .31f, .018f}, P(darkCedar, M_BENCHWOOD));
        m.roundBox(M4::translate({.52f, .52f, .016f}), {.33f, .24f, .012f}, .006f, P(cedar, M_BENCHWOOD), 1);
        m.box(M4::translate({.52f, .11f, .034f}), {.46f, .095f, .005f}, P(brass, M_GOLD));
        // Upper warm glazed window with crisp wood muntin bars (2x3 panes).
        m.box(M4::translate({.52f, 1.50f, 0}), {.40f, .54f, .010f}, P(warmGlass * .72f, M_WINDOW));
        m.box(M4::translate({.52f, 1.50f, 0}), {.018f, .54f, .024f}, P(cedar, M_BENCHWOOD));
        for (float my : {1.32f, 1.68f})
            m.box(M4::translate({.52f, my, 0}), {.40f, .016f, .024f}, P(cedar, M_BENCHWOOD));
        // Vertical brass pull handles on both sides of latch stile.
        for (int sd = -1; sd <= 1; sd += 2) {
            m.cylinder(M4::translate({.93f, .92f, sd * .062f}), .013f, .013f, .26f, P(brass, M_GOLD), 8);
            m.box(M4::translate({.93f, .95f, sd * .042f}), {.014f, .014f, .022f}, P(brass, M_GOLD));
            m.box(M4::translate({.93f, 1.15f, sd * .042f}), {.014f, .014f, .022f}, P(brass, M_GOLD));
        }
        // Festive holiday wreath on the outside face (+z) of the door!
        MeshData wr = wreath(s, .24f);
        m.append(wr, M4::trs({.52f, 1.52f, .048f}, Q::rx(PI / 2)));
        return rigidOn(m, 0);
    }
    case 55: case 56: case 57: case 58: {  // Animated 7-bone fluttering knitted skier scarf (Item 7.3)
        // Bones 0..6 run along -z (0..0.96 m behind collar), with woven knit stripes and tasseled fringe tip!
        static const uint32_t cA[4] = {0xc41c26, 0xe8b434, 0x1e6c3c, 0x2662a8};
        static const uint32_t cB[4] = {0xf4eee0, 0x1e3660, 0xd42228, 0xf2eee6};
        int ci = int(id - 55);
        V3 col0 = rgb(cA[ci]), col1 = rgb(cB[ci]);
        MeshData out;
        const float segL = .145f;
        for (int b = 0; b < 7; b++) {
            MeshData seg;
            float w = .062f + .004f * b;
            V3 col = (b & 1) ? col1 : col0;
            // Ribbed knit cloth segment with slight thickness and curved edges
            seg.roundBox(M4::translate({0, 0, -segL * .5f}), {w, .011f, segL * .56f}, .007f, P(col, M_KNIT), 2);
            // Contrasting stripe band across middle of segment
            seg.roundBox(M4::translate({0, 0, -segL * .5f}), {w * 1.01f, .012f, segL * .14f}, .005f, P((b & 1) ? col0 : col1, M_KNIT), 1);
            if (b == 6) {  // woven tassel fringes fluttering at the tail end
                for (int fr = -3; fr <= 3; fr++)
                    seg.cylinder(M4::trs({fr * .018f, 0, -segL}, Q::rx(-PI / 2)), .0045f, .003f, .095f, P(col1, M_KNIT), 5);
            }
            appendRigid(out, seg, b);
        }
        out.computeBounds(); return out;
    }
    case 59: case 60: {  // Animated 6-bone wind-flapping slalom ski flag (Item 7.3): 59=red, 60=blue
        // Bone 0 pinned at pole (x=0), bones 1..5 extend along +x across the 0.62 m pennant/banner.
        V3 col = id == 59 ? rgb(0xd42228) : rgb(0x2058a8);
        V3 stripe = rgb(0xf4f2ec);
        MeshData out;
        const float segW = .115f, halfH = .175f;
        for (int b = 0; b < 6; b++) {
            MeshData seg;
            float taper = 1.f - .06f * b;
            seg.roundBox(M4::translate({segW * .5f, 0, 0}), {segW * .56f, halfH * taper, .007f}, .004f, P(col, M_CLOTH), 1);
            // Crisp white horizontal racing stripe across the flag
            seg.box(M4::translate({segW * .5f, 0, 0}), {segW * .56f, .036f * taper, .009f}, P(stripe, M_CLOTH));
            appendRigid(out, seg, b);
        }
        out.computeBounds(); return out;
    }
    case 200: case 201: {  // Superior collar knits (rigid to the chest)
        bool child = id == 201; Bind j = bindFor(ActorGroup::Cast, bodyModel);
        float hs = (j[HEAD].y - j[LSOLE].y) / 1.54f;
        V3 base{0, j[LSHOULDER].y + .03f * hs, j[CHEST].z + .02f * hs};
        V3 c0 = child ? rgb(0xf7b637) : rgb(0x4faaaa), c1 = child ? rgb(0x67282f) : rgb(0xdce7cf);
        MeshData m; m.torus(M4::translate(base), .075f * hs, .036f * hs, P(c0, M_KNIT), 24, 10);
        m.torus(M4::translate(base + V3{0, .03f * hs, 0}), .07f * hs, .028f * hs, P(c1, M_KNIT), 24, 8);
        for (int k = 0; k < 4; k++) m.roundBox(M4::translate(base + V3{.05f * hs, -.05f * hs - k * .05f * hs, .09f * hs}), V3{.03f, .024f, .008f} * hs, .005f * hs, P(k & 1 ? c1 : c0, M_KNIT), 2);
        return rigidOn(m, CHEST);
    }
    default: return {};
    }
}

// ------------------------------------------------------------------ village props
MeshData villageProp(unsigned id, Style s, bool highDetail = false) {
    const V3 black = rgb(0x18191b), brass = rgb(0xd9b13b), red = rgb(0x9a1a1a), green = rgb(0x1d4a33);
    switch (id) {
    case 0: {  // Locomotive body (faces +x). Open side cab windows so WP1 engineer is clearly visible (Item 7.2). Bone 1: regulator lever.
        MeshData out, m;
        m.cylinder(M4::trs({-.9f, 1.55f, 0}, Q::rz(-PI / 2)), .6f, .6f, 3.5f, P(green, M_PAINT), 24);
        for (int k = 0; k < 3; k++) m.torus(M4::trs({-.4f + k * 1.1f, 1.55f, 0}, Q::rz(PI / 2)), .61f, .025f, P(brass, M_GOLD), 24, 6);
        m.cylinder(M4::trs({2.6f, 1.55f, 0}, Q::rz(-PI / 2)), .62f, .62f, .08f, P(black, M_METAL), 24);
        m.cylinder(M4::translate({1.28f, 2.0f, 0}), .2f, .28f, .45f, P(black, M_METAL), 14);
        m.cylinder(M4::translate({1.28f, 2.45f, 0}), .3f, .24f, .15f, P(black, M_METAL), 14);
        m.sphere(M4::trs({.3f, 2.15f, 0}, {}, {.2f, .2f, .2f}), P(brass, M_GOLD), 12, 8);
        // Open-windowed heritage steam cab (x in [-2.65, -1.15], z in [-0.85, +0.85], y in [0.95, 2.85]):
        // Lower cab floor, front boiler-backhead wall (with warm firebox glow), lower side wainscoting up to sill (y=1.68),
        // sturdy corner pillars + brass window trim + handrails, leaving wide open side windows (y=1.68..2.74) exposing the engineer!
        m.box(M4::translate({-1.90f, 1.04f, 0}), {.76f, .09f, .86f}, P(rgb(0x3a281c), M_WOOD));                   // cab floor
        m.roundBox(M4::translate({-1.20f, 1.88f, 0}), {.08f, .92f, .84f}, .03f, P(green, M_PAINT), 1);            // front cab wall
        m.box(M4::translate({-1.29f, 1.48f, 0}), {.03f, .38f, .52f}, P(rgb(0xff9840), M_WINDOW));                 // warm firebox/gauge glow inside cab!
        m.box(M4::translate({-1.14f, 2.30f, 0}), {.02f, .26f, .50f}, P(rgb(0xffc77a), M_WINDOW));                 // front lookout glass
        // Lower side wainscoting panels below window sill (y = 0.96..1.68)
        for (int sd = -1; sd <= 1; sd += 2) {
            m.roundBox(M4::translate({-1.90f, 1.32f, sd * .81f}), {.74f, .36f, .05f}, .025f, P(green, M_PAINT), 1);
            m.box(M4::translate({-1.90f, 1.69f, sd * .82f}), {.74f, .03f, .065f}, P(brass, M_GOLD));              // brass windowsill armrest
            // Front and rear corner pillars framing the wide open engineer cab window
            m.roundBox(M4::translate({-1.22f, 2.25f, sd * .80f}), {.075f, .58f, .06f}, .02f, P(green, M_PAINT), 1);
            m.roundBox(M4::translate({-2.56f, 2.25f, sd * .80f}), {.09f, .58f, .06f}, .02f, P(green, M_PAINT), 1);
            // Upper valance & brass grab rail along cab side
            m.box(M4::translate({-1.90f, 2.75f, sd * .81f}), {.74f, .08f, .05f}, P(green, M_PAINT));
            m.cylinder(M4::translate({-2.64f, 1.25f, sd * .84f}), .016f, .016f, 1.30f, P(brass, M_GOLD), 8);
        }
        // Rear half-bulkhead on far side + warm cab ceiling lamp illuminating the engineer clearly!
        m.box(M4::translate({-2.58f, 1.32f, 0}), {.06f, .36f, .80f}, P(green, M_PAINT));
        m.sphere(M4::trs({-1.85f, 2.72f, 0}, {}, {.14f, .06f, .14f}), P(rgb(0xffe2a8), M_LAMP), 10, 6);
        m.roundBox(M4::translate({-1.9f, 2.88f, 0}), {.88f, .07f, .96f}, .05f, P(black, M_METAL), 2);
        m.roundBox(M4::translate({-1.9f, 2.98f, 0}), {.84f, .06f, .93f}, .06f, P({.93f, .95f, .98f}, M_SNOW), 2);
        m.box(M4::translate({.3f, .92f, 0}), {2.6f, .1f, .78f}, P(red, M_PAINT));
        m.sphere(M4::trs({2.72f, 1.5f, 0}, {}, {.08f, .18f, .18f}), P(rgb(0xfff0c0), M_LAMP), 12, 8);
        m.cone(M4::trs({3.05f, .5f, 0}, Q::rz(-1.0f)), .65f, .55f, P(red, M_PAINT), 4);
        // Cylinders and steam chest.
        for (int sd = -1; sd <= 1; sd += 2) m.cylinder(M4::trs({1.2f, .78f, sd * .62f}, Q::rz(-PI / 2)), .18f, .18f, .7f, P(black, M_METAL), 12);
        appendRigid(out, m, 0);
        out.signFace(M4::translate({-1.9f, 1.34f, .875f}), .60f, .20f, 17, true, 0);
        MeshData lever; lever.cylinder(M4::trs({-1.46f, 1.34f, .095f}, fromTo({0, 1, 0}, normalize(V3{-1.63f + 1.46f, 1.578f - 1.34f, .007f}))), .02f, .015f, .3f, P(brass, M_GOLD), 6);
        appendRigid(out, lever, 1);
        out.computeBounds(); return out;
    }
    case 1: case 2: {  // driving wheel r .5 / truck wheel r .302, axis z, spun by rz
        float r = id == 1 ? .5f : .302f; MeshData m;
        m.torus(M4::rotate(Q::rx(PI / 2)), r * .93f, r * .07f, P(red, M_PAINT), 32, 8);
        m.cylinder(M4::trs({0, 0, -.04f}, Q::rx(PI / 2)), r * .14f, r * .14f, .08f, P(black, M_METAL), 12);
        for (int k = 0; k < (id == 1 ? 12 : 8); k++) { float a = TAU * k / (id == 1 ? 12 : 8); m.box(M4::trs({std::cos(a) * r * .5f, std::sin(a) * r * .5f, 0}, Q::rz(a)), {r * .42f, r * .035f, .02f}, P(red, M_PAINT)); }
        if (id == 1) m.box(M4::trs({0, -r * .45f, 0}, {}), {r * .35f, r * .18f, .03f}, P(red, M_PAINT));
        return rigidOn(m, 0);
    }
    case 3: { MeshData m; m.roundBox(M4::translate({1.08f, 0, 0}), {1.14f, .05f, .025f}, .02f, P(rgb(0xb8bcc4), M_STEEL), 2); return rigidOn(m, 0); }
    case 4: { MeshData m; m.roundBox(M4::translate({.795f, 0, 0}), {.82f, .045f, .025f}, .02f, P(rgb(0xb8bcc4), M_STEEL), 2); return rigidOn(m, 0); }
    case 5: { MeshData m; m.box(M4{}, {.12f, .08f, .06f}, P(rgb(0x6a6a70), M_STEEL)); return rigidOn(m, 0); }
    case 6: {  // tender (coal car — spinning red spoked TruckWheels are emitted separately by village.hpp:train!)
        MeshData out, m; m.roundBox(M4::translate({0, 1.45f, 0}), {1.6f, .7f, .85f}, .06f, P(green, M_PAINT), 2);
        m.roundBox(M4::translate({0, 2.15f, 0}), {1.5f, .12f, .75f}, .08f, P(rgb(0x141414), M_ROCK), 2);
        m.box(M4::translate({0, .85f, 0}), {1.6f, .1f, .7f}, P(black, M_METAL));
        // Truck journal side-frames above the spinning red spoked TruckWheel axles (at x = -.73, +.73, y = .423)
        for (float x : {-.73f, .73f}) for (int sd = -1; sd <= 1; sd += 2)
            m.box(M4::translate({x, .72f, sd * .58f}), {.22f, .08f, .05f}, P(black, M_METAL));
        appendRigid(out, m, 0);
        out.signFace(M4::translate({0, 1.48f, .86f}), 1.05f, .35f, 18, true, 0);
        out.computeBounds(); return out;
    }
    case 7: {  // open excursion coach: low sides, roof on posts so passengers show (spinning red spoked TruckWheels emitted by village.hpp!)
        MeshData out, m; m.box(M4::translate({0, .85f, 0}), {2.15f, .06f, .95f}, P(rgb(0x5a3a22), M_WOOD));
        for (int sd = -1; sd <= 1; sd += 2) m.roundBox(M4::translate({0, 1.15f, sd * .95f}), {2.15f, .28f, .05f}, .03f, P(rgb(0x8a1f1f), M_PAINT), 2);
        for (int ex = -1; ex <= 1; ex += 2) m.roundBox(M4::translate({ex * 2.15f, 1.15f, 0}), {.05f, .28f, .95f}, .03f, P(rgb(0x8a1f1f), M_PAINT), 2);
        for (float x : {-2.05f, -.7f, .7f, 2.05f}) for (int sd = -1; sd <= 1; sd += 2) m.cylinder(M4::translate({x, 1.3f, sd * .92f}), .035f, .035f, 1.3f, P(brass, M_GOLD), 8);
        m.roundBox(M4::translate({0, 2.62f, 0}), {2.3f, .07f, 1.1f}, .06f, P(rgb(0x8a1f1f), M_PAINT), 2);
        m.roundBox(M4::translate({0, 2.72f, 0}), {2.25f, .07f, 1.05f}, .07f, P({.93f, .95f, .98f}, M_SNOW), 2);
        for (float x : {-1.5f, -.48f, .52f, 1.5f}) m.roundBox(M4::translate({x, 1.08f, 0}), {.18f, .2f, .8f}, .04f, P(rgb(0x6a4a2a), M_WOOD), 1);
        m.append(stringLights(s, {{-2.2f, 2.55f, 1.0f}, {2.2f, 2.55f, 1.0f}}, 18, 7, nullptr, .1f), M4{});
        appendRigid(out, m, 0);
        out.signFace(M4::translate({0, 1.16f, 1.01f}), .78f, .24f, 19, true, 0);
        out.computeBounds(); return out;
    }
    case 8: {  // 2.7 m of track
        MeshData m; for (int sd = -1; sd <= 1; sd += 2) m.box(M4::translate({0, .1f, sd * .616f}), {1.35f, .04f, .03f}, P(rgb(0x6a6a70), M_STEEL));
        for (int k = 0; k < 4; k++) m.box(M4::translate({-1.0f + k * .675f, .03f, 0}), {.11f, .04f, .85f}, P(rgb(0x3a2a20), M_WOOD));
        return rigidOn(m, 0);
    }
    case 10: { MeshData c = cutter(s, rgb(0x5a1515), rgb(0xd9b13b), highDetail); MeshData m; m.append(c, M4::rotate(Q::ry(PI / 2))); return rigidOn(m, 0); }
    case 11: { MeshData t = toboggan(s, rgb(0xa8322a), highDetail); MeshData m; m.append(t, M4::rotate(Q::ry(PI / 2))); return rigidOn(m, 0); }
    case 12: return rigidOn(strap(.008f, rgb(0x2a1a12), M_LEATHER), 0);
    case 13: return rigidOn(strap(.006f, rgb(0xc8a46a), M_CLOTH), 0);
    case 31: case 32: return rigidOn(strap(.012f, rgb(0x2a1a12), M_LEATHER), 0);
    case 33: {  // towline: 8 links, bone i spans x in [i/8,(i+1)/8]
        MeshData out;
        for (int i = 0; i < 8; i++) {
            MeshData seg; seg.tube({{i / 8.f, 0, 0}, {(i + 1) / 8.f, 0, 0}}, {.01f, .01f}, P(rgb(0xc8a46a), M_CLOTH), 5);
            appendRigid(out, seg, i);
        }
        out.computeBounds(); return out;
    }
    case 14: case 15: case 16: {  // signboards: posts, framed board with painted lettering, icicles (bones 1..12), corner snow/ornaments (13..16)
        Bind j = bindFor(ActorGroup::Village, id);
        float W = j[17].x, H = j[17].y, yc = j[17].z;
        uint8_t layer = uint8_t(12 + (id - 14));  // 12 station, 13 cutter, 14 sled
        V3 wood = rgb(0x3e2a1d), trimCol = rgb(0x523826);
        MeshData out, base;
        for (int sd = -1; sd <= 1; sd += 2) {
            float px = sd * W * .44f;
            base.cylinder(M4::translate({px, 0, -.01f}), .052f, .046f, yc + H * .56f, P(wood, M_WOOD), 10);
            base.sphere(M4::trs({px, yc + H * .58f, -.01f}, {}, {.06f, .045f, .06f}), P(trimCol, M_WOOD), 10, 6);
            base.sphere(M4::trs({px, yc + H * .61f, -.01f}, {}, {.052f, .028f, .052f}), P({.93f, .95f, .98f}, M_SNOW), 8, 6);
        }
        // Moulded timber frame and backing board centred on j[17].z (so unused icicles retracted there stay hidden inside).
        base.roundBox(M4::translate({0, yc, 0}), {W * .5f + .045f, H * .5f + .045f, .036f}, .018f, P(wood, M_WOOD), 2);
        base.roundBox(M4::translate({0, yc + H * .5f + .05f, .005f}), {W * .5f + .08f, .045f, .068f}, .038f, P({.93f, .95f, .98f}, M_SNOW), 2);
        appendRigid(out, base, 0);
        out.signFace(M4::translate({0, yc, .039f}), W * .5f, H * .5f, layer, true, 0);
        // Bones 1..12: hanging icicles along the lower rim (village.hpp scales y and retracts unused ones into wood).
        for (int b = 1; b <= 12; b++) {
            MeshData ic;
            float len = H * .22f;
            ic.cone(M4::trs(j[size_t(b)] + V3{0, .01f, .01f}, Q::rx(PI)), .016f, len, P({.82f, .90f, .98f}, M_ICE), 7);
            appendRigid(out, ic, b);
        }
        // Bones 13..16: corner frost cushions / festive corner berries.
        for (int b = 13; b <= 16; b++) {
            MeshData o;
            bool topCorner = b >= 15;
            o.sphere(M4::trs(j[size_t(b)] + V3{0, topCorner ? .015f : -.01f, .005f}, {}, {.048f, .034f, .03f}),
                     P(topCorner ? V3{.93f, .95f, .98f} : rgb(0x1f5a38), topCorner ? M_SNOW : M_NEEDLES), 8, 6);
            o.sphere(M4::trs(j[size_t(b)] + V3{0, 0, .022f}, {}, V3{1, 1, 1} * .022f),
                     P(b & 1 ? rgb(0xc4161c) : rgb(0xe0b84a), M_GLASSORN), 8, 6);
            appendRigid(out, o, b);
        }
        out.computeBounds(); return out;
    }
    case 17: {
        MeshData out, m = marketStall(s, rgb(0xc4161c), 17);
        // Framed headboard above the market stall awning.
        m.roundBox(M4::translate({0, 2.74f, .46f}), {.92f, .27f, .032f}, .015f, P(rgb(0x3e2a1d), M_WOOD), 1);
        m.roundBox(M4::translate({0, 3.03f, .46f}), {.95f, .035f, .055f}, .03f, P({.93f, .95f, .98f}, M_SNOW), 2);
        appendRigid(out, m, 0);
        out.signFace(M4::translate({0, 2.74f, .495f}), .88f, .24f, 15, true, 0);
        out.computeBounds(); return out;
    }
    case 18: { MeshData m; m.sphere(M4::trs({0, -.08f, 0}, {}, {.1f, .12f, .08f}), P(rgb(0xb08a5a), M_CLOTH), 12, 8); m.torus(M4::translate({0, 0, 0}), .04f, .008f, P(rgb(0x7a5a3a), M_CLOTH), 10, 4); return rigidOn(m, 0); }
    case 19: { MeshData m; m.cylinder(M4::rotate(Q::rx(PI / 2)), .012f, .012f, .003f, P(rgb(0xe0b84a), M_GOLD), 12); return rigidOn(m, 0); }
    case 20: {
        MeshData out, m = windmill(s);
        // Framed signboard above the mill doorway (clear of the sails hub at y=1.88, z=.63).
        m.roundBox(M4::translate({0, 3.82f, 1.07f}), {.62f, .2f, .028f}, .012f, P(rgb(0x3e2a1d), M_WOOD), 1);
        appendRigid(out, m, 0);
        out.signFace(M4::translate({0, 3.82f, 1.102f}), .58f, .175f, 16, true, 0);
        out.computeBounds(); return out;
    }
    case 21: { MeshData m = windmillSails(s); return rigidOn(m, 0); }
    case 22: { MeshData m; m.cylinder(M4::translate({0, -.08f, 0}), .32f, .32f, .16f, P(rgb(0x8a8680), M_STONE), 20); return rigidOn(m, 0); }
    case 23: { MeshData w = wreath(s, .2f); MeshData m; m.append(w, M4::rotate(Q::rx(PI / 2))); return rigidOn(m, 0); }
    case 24: { MeshData m; m.tube({{0, -.03f, 0}, {0, 0, .01f}, {0, .02f, .02f}}, {.006f, .006f, .006f}, P(brass, M_GOLD), 5); return rigidOn(m, 0); }
    case 9: {  // realistic horse body (faces +x): bones 0 body, 15 neck base, 2/3/4 neck, 13 head, 14/6 tail, 7..10 hooves
        Bind h = bindFor(ActorGroup::Village, 9); Bind L = bindFor(ActorGroup::Village, 30);
        SdfModel m; m.cell = .013f; m.weightSharpness = 1.f / .028f;
        const V3 bay = rgb(0x70391c), darkBay = rgb(0x3a1c0e), dark = rgb(0x1a1310), blaze = rgb(0xf0eae0);
        auto coatP = [](V3 c) { return P(c, M_HORSECOAT); };
        // Muscular barrel, chest/shoulders, withers, back hollow and rounded croup.
        m.ellipsoid({-.04f, 1.35f, 0}, {.76f, .35f, .29f}, 0, coatP(bay), .10f).noiseAmp = s == Style::Miniature ? .0025f : 0;
        m.ellipsoid({.42f, 1.44f, 0}, {.34f, .34f, .27f}, 0, coatP(bay), .09f);     // broad muscular chest
        m.ellipsoid({.22f, 1.62f, 0}, {.22f, .16f, .19f}, 0, coatP(bay), .08f);     // withers
        m.ellipsoid({-.56f, 1.44f, 0}, {.36f, .32f, .29f}, 0, coatP(bay), .09f);    // muscular croup/hindquarters
        // Smooth muscular S-arch carriage-horse neck (Item 5.2, studies/r1/s14/horse-anatomy-and-gait-study.md):
        // Eliminate the backward h[2].x kink by building a continuous forward-arching crest & full brisket-to-throatlatch
        // musculature blended cleanly across bones 15 -> 2 -> 3 -> 4!
        const V3 nBase = {h[15].x - .04f, h[15].y + .06f, 0};
        const V3 nLow  = {mix(h[15].x, h[3].x, .38f) + .04f, mix(h[15].y, h[3].y, .45f), 0};
        const V3 nMid  = {h[3].x + .03f, h[3].y + .01f, 0};
        const V3 nTop  = {h[4].x + .01f, h[4].y - .02f, 0};
        // Muscular dorsal crest ridge + deeper lower throat/brachiocephalicus muscle
        m.capsule(nBase + V3{-.08f, .09f, 0}, nLow + V3{-.05f, .06f, 0}, .23f, .195f, 15, coatP(bay), .08f, 2);
        m.capsule(nLow + V3{-.05f, .06f, 0}, nMid + V3{-.04f, .05f, 0}, .195f, .158f, 2, coatP(bay), .06f, 3);
        m.capsule(nMid + V3{-.04f, .05f, 0}, nTop + V3{-.03f, .03f, 0}, .155f, .122f, 3, coatP(bay), .05f, 4);
        // Full ventral neck/windpipe sweep rising gracefully from chest to throatlatch (zero kink!)
        m.capsule({.52f, 1.44f, 0}, nMid + V3{.06f, -.07f, 0}, .21f, .135f, 15, coatP(bay), .075f, 3);
        m.capsule(nMid + V3{.06f, -.07f, 0}, h[4] + V3{.04f, -.09f, 0}, .135f, .098f, 3, coatP(bay), .045f, 4);

        // Photorealistic anatomical equine head on bone 13 (true wedge-shaped equine cranium, integrated masseter cheek
        // & jawline sweeping cleanly into throatlatch, straight tapered nasal bridge, soft square-rounded velvety muzzle).
        const V3 poll    = h[4] + V3{.02f, .02f, 0};
        const V3 brow    = h[13] + V3{.03f, .05f, 0};
        const V3 cheekC  = h[13] + V3{-.03f, -.055f, 0};
        const V3 midNose = h[13] + V3{.20f, -.10f, 0};
        const V3 muzzle  = h[13] + V3{.35f, -.255f, 0};
        m.ellipsoid(poll + V3{.01f, -.02f, 0}, {.105f, .095f, .090f}, 13, coatP(bay), .045f);
        m.ellipsoid(brow, {.098f, .084f, .096f}, 13, coatP(bay), .038f);             // broad planar equine forehead
        // Smooth throatlatch bridge tying poll & cheek seamlessly to upper neck (eliminates floating jowl!)
        m.capsule(poll + V3{-.05f, -.07f, 0}, cheekC + V3{.02f, -.01f, 0}, .096f, .092f, 13, coatP(bay), .042f, 4);
        for (int sd = -1; sd <= 1; sd += 2) {
            // Integrated rounded masseter cheek & lower mandible tapering forward smoothly into the chin
            m.ellipsoid(cheekC + V3{0, 0, sd * .034f}, {.098f, .086f, .064f}, 13, coatP(bay), .042f);
            m.capsule(cheekC + V3{.02f, -.02f, sd * .030f}, muzzle + V3{-.06f, -.028f, sd * .018f}, .062f, .034f, 13, coatP(bay), .030f);
            // Subtle supraorbital brow arch over each lateral eye
            m.ellipsoid(brow + V3{.012f, .024f, sd * .074f}, {.044f, .022f, .024f}, 13, coatP(bay), .016f);
        }
        // Straight-to-gently-tapered equine nasal bridge & facial crest
        m.capsule(brow + V3{.02f, -.01f, 0}, midNose, .084f, .066f, 13, coatP(bay), .032f);
        m.capsule(midNose, muzzle - V3{.035f, -.025f, 0}, .066f, .056f, 13, coatP(bay), .028f);
        // Sculpted soft velvety square-rounded muzzle, upper/lower lip cleft, chin groove & crescent nostrils
        m.ellipsoid(muzzle, {.066f, .058f, .064f}, 13, coatP(rgb(0x281e1a)), .020f).priority = .012f;
        m.ellipsoid(muzzle + V3{-.046f, -.036f, 0}, {.046f, .036f, .048f}, 13, coatP(rgb(0x281e1a)), .016f).priority = .012f;
        for (int sd = -1; sd <= 1; sd += 2) {
            auto& nos = m.ellipsoid(muzzle + V3{-.004f, .016f, sd * .045f}, {.020f, .016f, .015f}, 13, P(rgb(0x140e0c), M_SKIN), .005f);
            nos.priority = .018f;
        }
        // Alert curved tulip-shaped horse ears with concave inner ear bowls
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 e0 = poll + V3{-.01f, .06f, sd * .056f};
            V3 e1 = poll + V3{.015f, .17f, sd * .072f};
            V3 e2 = poll + V3{.038f, .25f, sd * .052f};
            m.capsule(e0, e1, .036f, .025f, 13, coatP(bay), .010f);
            m.capsule(e1, e2, .025f, .009f, 13, coatP(darkBay), .008f);
        }
        // Continuous sculpted dark under-crest mane volume along dorsal ridge (prevents any bald gaps along the neck!)
        m.capsule(nBase + V3{-.16f, .22f, 0}, nLow + V3{-.14f, .19f, 0}, .065f, .062f, 15, P(dark, M_HAIR), .022f, 2).priority = .008f;
        m.capsule(nLow + V3{-.14f, .19f, 0}, nMid + V3{-.13f, .17f, 0}, .062f, .056f, 2, P(dark, M_HAIR), .020f, 3).priority = .008f;
        m.capsule(nMid + V3{-.13f, .17f, 0}, poll + V3{-.07f, .10f, 0}, .056f, .042f, 3, P(dark, M_HAIR), .018f, 4).priority = .008f;
        for (int k = 0; k < 4; k++) {  // hooves: fetlock to ground with angled equine hoof wall & subtle feathering
            V3 crown = h[size_t(7 + k)], fet = L[size_t(4 + 4 * k)];
            m.capsule(fet, crown + V3{0, .02f, 0}, .052f, .058f, 7 + k, coatP(dark), .02f);
            m.ellipsoid(fet + V3{-.022f, -.018f, 0}, {.036f, .038f, .042f}, 7 + k, P(dark, M_HAIR), .012f);  // fetlock tuft
            m.capsule(crown + V3{.005f, .005f, 0}, crown + V3{.026f, -.082f, 0}, .064f, .074f, 7 + k, P(rgb(0x241f1c), M_GLOSSY), .009f).priority = .005f;
        }
        // Harness: padded leather collar and saddle pad.
        auto& col = m.torus(mix(h[15], h[2], .3f) + V3{0, -.05f, 0}, .23f, .046f, 15, P(rgb(0x3a1a12), M_LEATHER), .01f, Q::rz(-.9f) * Q::rx(PI / 2));
        col.priority = .012f;
        auto& pad = m.box({.24f, 1.71f, 0}, {.2f, .05f, .31f}, .04f, 0, P(rgb(0x8a1f1f), M_LEATHER), .01f);
        pad.priority = .012f;
        // Coat painter: rich bay shading, darker dorsal crest, subtle flank dapples, white forehead star & nose blaze.
        m.painter = [=, brow = brow, midNose = midNose](V3 p, V3 n, const Paint& base) -> Paint {
            if (base.mat != M_HORSECOAT || length(base.color - bay) > .03f) return base;
            Paint out = base;
            // White forehead star & slender nasal blaze.
            if (n.x > .45f && std::fabs(p.z) < .026f && p.y > midNose.y - .02f && p.y < brow.y + .04f && p.x > brow.x - .01f) {
                float w = p.y > brow.y - .03f ? .024f : .013f;
                if (std::fabs(p.z) < w) { out.color = blaze; return out; }
            }
            // Rich bay tone variation: slightly darker along spine/withers and lower chest, warm chestnut flanks.
            float dap = .5f + .5f * std::sin(p.x * 16.f + std::sin(p.y * 14.f)) * std::cos(p.y * 15.f + p.z * 12.f);
            float warm = smoothstep(1.1f, 1.55f, p.y) * (1.f - smoothstep(1.55f, 1.85f, p.y));
            out.color = mix(darkBay, bay * V3{1.12f, 1.02f, .92f}, clamp(.45f + .45f * warm + .14f * dap, 0.f, 1.f));
            return out;
        };
        MeshData mesh = polygonize(m);
        // Real-hair helper: adds a curved hair ribbon/tress with M_ANIMALHAIR & setStrand() tangents, skinned to one bone.
        auto addHairLock = [&](const std::vector<V3>& pts, float w0, float w1, float thick, V3 col, int bone) {
            MeshData lk;
            const int nP = int(pts.size());
            const int ringN = 6;
            uint32_t base = uint32_t(lk.v.size());
            for (int k = 0; k < nP; k++) {
                float u = k / float(nP - 1);
                V3 tg = normalize(pts[std::min(k + 1, nP - 1)] - pts[std::max(k - 1, 0)]);
                V3 up = std::fabs(tg.y) > .9f ? V3{1, 0, 0} : V3{0, 1, 0};
                V3 s1 = normalize(cross(tg, up)), s2 = normalize(cross(s1, tg));
                float w = mix(w0, w1, u), th = thick * (1.f - .65f * u);
                for (int r = 0; r <= ringN; r++) {
                    float a = TAU * r / float(ringN);
                    V3 off = s1 * (std::cos(a) * w) + s2 * (std::sin(a) * th);
                    V3 nrm = normalize(s1 * (std::cos(a) / std::max(w, 1e-4f)) + s2 * (std::sin(a) / std::max(th, 1e-4f)));
                    uint32_t id = lk.add(pts[k] + off, nrm, P(col, M_ANIMALHAIR), bone);
                    setStrand(lk.v[id], tg);
                }
            }
            for (int k = 0; k < nP - 1; k++) for (int r = 0; r < ringN; r++) {
                uint32_t a = base + uint32_t(k * (ringN + 1) + r), b = a + uint32_t(ringN + 1);
                lk.quad(a, b, b + 1, a + 1);
            }
            appendRigid(mesh, lk, bone);
        };
        // Lush, thick multi-layered full winter mane (56 overlapping M_ANIMALHAIR tresses across crest + fuller forelock — Item 5.2)!
        const V3 manePts[4] = {nBase + V3{-.16f, .22f, 0}, nLow + V3{-.14f, .19f, 0}, nMid + V3{-.13f, .17f, 0}, poll + V3{-.05f, .10f, 0}};
        const int maneBones[4] = {15, 2, 3, 4};
        Rng hr(909);
        for (int layer = 0; layer < 2; layer++) {
            int nLocks = layer == 0 ? 30 : 26;
            for (int k = 0; k < nLocks; k++) {
                float u = (k + .5f * layer) / float(nLocks - 1);
                u = clamp(u, 0.f, 1.f);
                float segF = u * 3.f; int si = std::min(2, int(segF)); float sf = segF - si;
                V3 root = mix(manePts[si], manePts[si + 1], sf);
                int bone = maneBones[sf < .5f ? si : si + 1];
                // Richly cascades predominantly to +z (camera-facing side) with abundant locks draping over -z too so zero bald side!
                float side = (layer == 0) ? ((k % 3 == 0) ? -1.f : 1.f) : ((k % 4 == 0) ? -1.f : 1.f);
                float baseLen = (layer == 0 ? .26f : .34f) + .14f * std::sin(u * PI);
                float len = baseLen * hr.range(.85f, 1.18f);
                float sweep = hr.range(-.05f, .03f);
                float outZ = (layer == 0 ? .085f : .115f) + .02f * hr.uni();
                V3 p0 = root + V3{0, .01f, side * .015f};
                V3 p1 = root + V3{sweep * .5f - .03f, .04f, side * outZ};
                V3 p2 = root + V3{sweep - .065f, -len * .46f, side * (outZ + .075f)};
                V3 p3 = root + V3{sweep * 1.4f - .095f, -len, side * (outZ + .055f)};
                V3 hcol = dark * hr.range(.80f, 1.38f);
                addHairLock({p0, p1, p2, p3}, layer == 0 ? .040f : .034f, .007f, layer == 0 ? .024f : .019f, hcol, bone);
            }
        }
        // Full layered forelock draping richly between the ears over the forehead.
        for (int k = -3; k <= 3; k++) {
            float fk = k / 3.f;
            V3 f0 = poll + V3{.01f, .07f, fk * .038f};
            V3 f1 = brow + V3{.055f, .08f, fk * .048f};
            V3 f2 = brow + V3{.125f, -.055f - .025f * (1.f - std::fabs(fk)), fk * .052f};
            addHairLock({f0, f1, f2}, .030f, .005f, .016f, dark * (1.0f + .12f * std::fabs(fk)), 13);
        }
        // Lush multi-layered real-hair cascading tail (16 long curving tresses from dock bone 14 past bone 6).
        for (int k = 0; k < 16; k++) {
            float ang = TAU * k / 16.f;
            float rad = (k < 6) ? .018f : .038f;
            V3 d0 = h[14] + V3{-.02f, .02f + std::sin(ang) * rad * .5f, std::cos(ang) * rad};
            V3 d1 = mix(h[14], h[6], .45f) + V3{-.06f - .03f * hr.uni(), .04f, std::cos(ang) * .065f};
            V3 d2 = h[6] + V3{-.04f - .05f * hr.uni(), -.05f, std::cos(ang) * .085f + hr.range(-.02f, .02f)};
            V3 d3 = h[6] + V3{-.06f - .09f * hr.uni(), -.36f - .16f * hr.uni(), std::cos(ang) * .095f + hr.range(-.03f, .03f)};
            V3 hcol = dark * hr.range(.80f, 1.35f);
            addHairLock({d0, d1, d2, d3}, .030f, .006f, .018f, hcol, k % 3 == 0 ? 14 : 6);
        }
        // Glossy recessed dark eyes with eyelids & leather bridle + brass bit rings on head bone 13.
        MeshData headAcc;
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 ec = brow + V3{.01f, -.018f, sd * .082f};
            headAcc.sphere(M4::trs(ec, {}, {.020f, .022f, .016f}), P(rgb(0x100b09), M_EYE), 10, 8);
            headAcc.sphere(M4::trs(ec + V3{.010f, .008f, sd * .012f}, {}, V3{1, 1, 1} * .005f), P({3, 3, 3}, M_LAMP), 6, 4);
            // Bridle cheekpiece & brass bit ring.
            V3 bit = muzzle + V3{-.085f, .038f, sd * .058f};
            headAcc.tube({poll + V3{0, .03f, sd * .055f}, ec + V3{-.02f, .01f, sd * .014f}, bit}, {.009f, .009f, .009f}, P(rgb(0x2c160e), M_LEATHER), 6);
            headAcc.torus(M4::trs(bit, Q::ry(PI / 2)), .024f, .005f, P(rgb(0xe0b848), M_GOLD), 12, 5);
        }
        // Bridle browband & noseband.
        headAcc.tube({brow + V3{-.01f, .04f, -.086f}, brow + V3{.065f, .032f, 0}, brow + V3{-.01f, .04f, .086f}}, {.009f, .010f, .009f}, P(rgb(0x2c160e), M_LEATHER), 6);
        headAcc.torus(M4::trs(muzzle + V3{-.075f, .062f, 0}, Q::rz(.82f) * Q::ry(PI / 2)), .060f, .008f, P(rgb(0x2c160e), M_LEATHER), 16, 6);
        appendRigid(mesh, headAcc, 13);
        MeshData bells; for (int k = -2; k <= 2; k++) bells.sphere(M4::trs(mix(h[15], h[2], .3f) + V3{-.05f, -.2f + .05f * std::fabs(float(k)), k * .07f}, {}, V3{1, 1, 1} * .025f), P(rgb(0xe8c04a), M_GOLD), 8, 6);
        appendRigid(mesh, bells, 15);
        mesh.computeBounds(); return mesh;
    }
    case 30: {  // horse legs: per leg bones b..b+3 (hip, knee, cannon, fetlock) using M_HORSECOAT
        Bind L = bindFor(ActorGroup::Village, 30);
        SdfModel m; m.cell = .012f; m.weightSharpness = 1.f / .025f;
        V3 bay = rgb(0x70391c), dark = rgb(0x1a1310);
        for (int k = 0; k < 4; k++) {
            int b = 1 + 4 * k; bool hind = L[size_t(b)].x < 0;
            m.capsule(L[size_t(b)] + V3{0, .06f, 0}, L[size_t(b + 1)], hind ? .15f : .12f, .082f, b, P(bay, M_HORSECOAT), .04f, b + 1);
            m.capsule(L[size_t(b + 1)], L[size_t(b + 2)], .072f, .046f, b + 1, P(bay, M_HORSECOAT), .03f, b + 2);
            m.capsule(L[size_t(b + 2)], L[size_t(b + 3)], .044f, .040f, b + 2, P(dark, M_HORSECOAT), .02f, b + 3);
        }
        return polygonize(m);
    }
    case 36: {  // depot light cable: 16 axial segments along +x (0..1) on bones 0..15 (upstream Depot/depot.hpp)
        MeshData out;
        V3 spruceCol = rgb(0x273a32);
        for (int b = 0; b < 16; b++) {
            MeshData seg;
            seg.cylinder(M4::rotate(Q::rz(-PI / 2)), .013f, .013f, 1.f, P(spruceCol, M_PAINT), 7, false);
            appendRigid(out, seg, b);
        }
        out.computeBounds(); return out;
    }
    case 37: {  // depot bulbs: 12 sockets and teardrop festive lamps on bones 0..11
        MeshData out;
        const V3 spruceCol = rgb(0x273a32);
        const V3 lampCol[3] = {rgb(0xff7250), rgb(0xffd271), rgb(0x6de9c1)};
        const std::vector<V2> sockProf = {{.017f, -.044f}, {.020f, -.028f}, {.018f, -.010f}, {.008f, .002f}};
        const std::vector<V2> bulbProf = {{.002f, -.112f}, {.017f, -.092f}, {.026f, -.070f}, {.025f, -.056f}, {.014f, -.043f}};
        for (int b = 0; b < 12; b++) {
            MeshData lamp;
            lamp.lathe(M4{}, sockProf, P(spruceCol, M_PAINT), 9);
            lamp.lathe(M4{}, bulbProf, P(lampCol[b % 3], M_LAMP), 12);
            appendRigid(out, lamp, b);
        }
        out.computeBounds(); return out;
    }
    case 38: {  // depot blown-glass ornaments: 4 drops (baubles and finials with brass caps/bands) on bones 0..3
        MeshData out;
        const V3 glassCol[4] = {rgb(0xb22c37), rgb(0xd39531), rgb(0x2a7f7f), rgb(0xc1cac6)};
        const std::vector<V2> capProf = {{.014f, -.054f}, {.024f, -.044f}, {.020f, -.030f}, {.006f, -.026f}, {.006f, 0.f}};
        for (int b = 0; b < 4; b++) {
            MeshData orn;
            orn.lathe(M4{}, capProf, P(brass, M_GOLD), 12);
            float rad = (b % 2) ? .067f : .081f, h = (b % 2) ? .20f : .16f;
            std::vector<V2> prof;
            for (int k = 0; k <= 16; k++) {
                float f = k / 16.f;
                prof.push_back({std::max(.001f, std::sin(PI * f) * rad * (b % 2 ? .54f + .8f * f : 1.f)), -.045f - h * (1.f - f)});
            }
            orn.lathe(M4{}, prof, P(glassCol[b], M_GLASSORN), 20);
            std::vector<V2> band;
            for (float f : {.465f, .485f, .50f})
                band.push_back({.002f + std::sin(PI * f) * rad * (b % 2 ? .54f + .8f * f : 1.f), -.045f - h * (1.f - f)});
            orn.lathe(M4{}, band, P(brass, M_GOLD), 20);
            appendRigid(out, orn, b);
        }
        out.computeBounds(); return out;
    }
    default: return {};
    }
}

// ------------------------------------------------------------------ wildlife
MeshData wildlifeMesh(unsigned id, Style s, unsigned variant) {
    Bind j = bindFor(ActorGroup::Wildlife, id);
    BeastLook L; L.seed = id * 17 + variant;
    switch (id) {
    case 0: L.santaHat = true; return buildBeast(Beast::Sow, L, s, &j).mesh;
    case 1: L.sweater = true;
        if (variant & 1) { L.sweaterColor = rgb(0x1f6a3c); L.sweater2 = rgb(0xf2efe6); }
        else { L.sweaterColor = rgb(0xc4161c); L.sweater2 = rgb(0x2f7a3c); }
        return buildBeast(Beast::Cub, L, s, &j).mesh;
    case 2: L.coat = rgb(0x7a5a40); L.antlers = true; L.collarBells = true; return buildBeast(Beast::Hind, L, s, &j).mesh;
    case 3: L.coat = rgb(0x8a6648); L.collarBells = true; return buildBeast(Beast::Calf, L, s, &j).mesh;
    case 4: L.coat = rgb(0xe8eef4); return buildBeast(Beast::Yeti, L, s, &j).mesh;
    case 5: return buildBeast(Beast::Owl, L, s, &j).mesh;
    case 6: L.coat = rgb(0x6e4c34); L.antlers = true; L.harness = true; L.collarBells = true; L.redNose = false; return buildBeast(Beast::Hind, L, s, &j).mesh;
    case 7: { MeshData m; std::vector<V3> p; for (int k = 0; k <= 6; k++) p.push_back({0, 0, k / 6.f}); m.tube(p, std::vector<float>(p.size(), .007f), P(rgb(0x8a1f1f), M_LEATHER), 5); return rigidOn(m, 0); }
    case 8: {  // crown star with its stem (stem grip at (0,.057,0))
        MeshData m = star(s, .13f); MeshData out; out.append(m, M4::translate({0, .2f, 0}));
        out.cylinder(M4{}, .012f, .012f, .1f, P(rgb(0xd9b13b), M_GOLD), 8);
        return rigidOn(out, 0);
    }
    default: return {};
    }
}

// ------------------------------------------------------------------ workshop (Glacier)
MeshData workshopMesh(unsigned id, Style s) {
    if (id < 2 || id == 3) {
        Bind j = bindFor(ActorGroup::Workshop, id == 3 ? 0u : id);
        Outfit o; o.hatKind = Hat::Elf; o.belt = true; o.scarfOn = false; o.coatButtons = true; o.boots = rgb(0x3a2412);
        o.lower = Lower::Trousers; o.mittens = rgb(0xe8dcc6); o.seed = 45 + id;
        if (id == 0) { o.coat = rgb(0x2f7a3c); o.coatTrim = rgb(0xf4ead2); o.trousers = rgb(0xb3121b); o.hat = rgb(0xb3121b); o.hatTrim = rgb(0xf2efe6); o.hair = rgb(0x6a3a1a); }
        else if (id == 1) { o.coat = rgb(0xa8232a); o.coatTrim = rgb(0xf4e4b8); o.trousers = rgb(0x1f6a3c); o.hat = rgb(0x1f6a3c); o.hatTrim = rgb(0xe0b84a); o.hair = rgb(0x8a6a40); o.hairStyle = HairStyle::Ponytail; }
        else { o.coat = rgb(0x1e4c7c); o.coatTrim = rgb(0xf4ead2); o.apron = true; o.apronColor = rgb(0xefe6d6); o.trousers = rgb(0xb3121b); o.hat = rgb(0x2f7a3c); o.hatTrim = rgb(0xe0b84a); o.hair = rgb(0x4a2e1a); }
        return buildHuman(Body::Elf, o, s, &j).mesh;
    }
    // Tree props: bone 1 ladder (ladder-local: side, height, outward); bones 2..16 ornaments hung at their hook.
    MeshData out;
    MeshData lad; float len = std::hypot(2.64f, 1.04f);
    for (int sd = -1; sd <= 1; sd += 2) lad.roundBox(M4::translate({sd * .17f, len * .5f, 0}), {.022f, len * .5f, .03f}, .01f, P(rgb(0x6a4a28), M_WOOD), 1);
    for (float y = .222f; y < len - .05f; y += .222f) lad.cylinder(M4::trs({-.17f, y, 0}, Q::rz(-PI / 2)), .014f, .014f, .34f, P(rgb(0xa8784a), M_WOOD), 6);
    appendRigid(out, lad, 1);
    const V3 glass[] = {rgb(0xb3121b), rgb(0xd9a53a), rgb(0x1f8a7a), rgb(0x9fb6cc)};
    for (int b = 2; b <= 16; b++) {
        MeshData o;
        o.cylinder(M4::translate({0, -.03f, 0}), .008f, .008f, .03f, P(rgb(0xd9b13b), M_GOLD), 6);
        o.sphere(M4::trs({0, -.075f, 0}, {}, V3{1, 1, 1} * .045f), P(glass[b % 4], M_GLASSORN), 14, 10);
        appendRigid(out, o, b);
    }
    out.computeBounds(); return out;
}

// ------------------------------------------------------------------ Ribbon Rink adults (built-in skates, long scarves)
MeshData rinkSkater(unsigned who, Style s) {
    Bind j = bindFor(ActorGroup::Rink, who);
    Outfit o; o.skates = true; o.lower = Lower::Trousers; o.trousers = rgb(0x3a4a6a); o.coatButtons = false;
    switch (who) {
    case 0: o.coat = rgb(0xb3192c); o.sweater = true; o.sweaterPattern = SweaterPattern::CandyCaneNordic;
        o.patternCol1 = rgb(0xf4efe2); o.patternCol2 = rgb(0x1e6e3c); o.patternCol3 = rgb(0xeec042);
        o.hatKind = Hat::None; o.hairStyle = HairStyle::Long; o.hair = rgb(0x8a7458); o.whiteSkates = true;
        o.scarf = rgb(0x1f5a3a); o.scarf2 = rgb(0xe8d8b8); o.mittens = rgb(0x1f5a3a); break;
    case 1: o.coat = rgb(0x1d5836); o.coatStyle = CoatStyle::ParkaFurTrim; o.coatTrim = rgb(0xeee6d8);
        o.hatKind = Hat::Santa; o.hat = rgb(0xb3121b); o.hatTrim = rgb(0xece4d0); o.pompom = rgb(0xece4d0); o.hair = rgb(0x2a201a);
        o.scarf = rgb(0xa8152a); o.scarf2 = rgb(0xe8d8b8); o.mittens = rgb(0xa8152a); o.boots = rgb(0x1c1a19); break;
    default: o.coat = rgb(0x7a1c28); o.sweater = true; o.sweaterPattern = SweaterPattern::GingerbreadArgyle;
        o.patternCol1 = rgb(0xf2e8d2); o.patternCol2 = rgb(0x1f683a); o.patternCol3 = rgb(0xe8b83a);
        o.hatKind = Hat::Beanie; o.hat = rgb(0xc8b48a); o.hatTrim = rgb(0xb8a070); o.hair = rgb(0x5a4434);
        o.scarf = rgb(0xc8b48a); o.scarf2 = rgb(0x9a1a2a); o.mittens = rgb(0x2a6a6e); o.whiteSkates = true; break;
    }
    o.seed = 300 + who;
    Body b = j[HEAD].y > 1.6f ? Body::AdultM : Body::Woman;
    return buildHuman(b, o, s, &j).mesh;
}
} // namespace

bool isParticleActor(ActorGroup g, unsigned model) {
    return (g == ActorGroup::Village && model == 25) || (g == ActorGroup::Cast && model == 18);
}

static MeshData buildActorMeshAt(ActorGroup g, unsigned model, Style s, unsigned variant, unsigned bodyModel, bool highDetail) {
    switch (g) {
    case ActorGroup::Cast: {
        bool person = model <= 8 || (model >= 22 && model <= 24) || (model >= 36 && model <= 38);
        return person ? castPerson(model, s, variant) : castProp(model, s, bodyModel);
    }
    case ActorGroup::Village: {
        bool person = (model >= 26 && model <= 29) || model == 34 || model == 35;
        return person ? villagePerson(model, s) : villageProp(model, s, highDetail);
    }
    case ActorGroup::Wildlife: return wildlifeMesh(model, s, variant);
    case ActorGroup::Workshop: return workshopMesh(model, s);
    case ActorGroup::Rink: return rinkSkater(model, s);
    default: return {};
    }
}

MeshData buildActorMesh(ActorGroup g, unsigned model, Style s, unsigned variant, unsigned bodyModel, unsigned lod) {
    struct Scale { float old; explicit Scale(float k) : old(gSdfCellScale) { gSdfCellScale = k; } ~Scale() { gSdfCellScale = old; } };
    Scale scale(lod == 1 ? kActorLodCell : 1.f);
    return buildActorMeshAt(g, model, s, variant, bodyModel, lod == 2);
}

} // namespace wp
