#include "whale_model.hpp"
#include "sdf.hpp"
#include "../core/random.hpp"

namespace wp {

MeshData buildWhale(Style s) {
    const bool mini = s == Style::Miniature;
    // Storybook: wet, glossy blue-black. Miniature: a hand-painted clay puppet.
    const uint8_t skin = mini ? M_PAINT : M_GLOSSY;
    const V3 body = mini ? rgb(0x2c3448) : rgb(0x232c40), chin = rgb(0xeef0f0), band = rgb(0xc9ced4), line = rgb(0x0e1118);
    const float clay = mini ? .0022f : 0.f, bl = mini ? 1.f : 1.3f;
    auto P = [&](V3 c) { return Paint{c, skin}; };

    SdfModel m; m.cell = .011f; m.weightSharpness = 1.f / .03f;
    // Barrel and the great bowhead head (a third of the body).
    m.ellipsoid({0, 0, .08f}, {.25f, .24f, .52f}, 0, P(body), .02f).noiseAmp = clay;
    m.ellipsoid({0, .02f, .5f}, {.215f, .21f, .34f}, 0, P(body), .08f * bl).noiseAmp = clay;
    // Bowed upper jaw (rostrum) and the deep lower lip.
    m.capsule({0, .15f, .32f}, {0, .065f, .82f}, .11f, .05f, 0, P(body), .06f * bl);
    m.ellipsoid({0, -.075f, .52f}, {.2f, .15f, .32f}, 0, P(body), .05f * bl).noiseAmp = clay;
    // Blowhole crown with the paired blowholes as two shallow dents.
    m.ellipsoid({0, .2f, .3f}, {.075f, .045f, .085f}, 0, P(body), .05f);
    for (int sd = -1; sd <= 1; sd += 2) {
        auto& hole = m.ellipsoid({sd * .022f, .242f, .305f}, {.012f, .012f, .024f}, 0, P(line), .006f);
        hole.subtract = true;
    }
    // White, speckled chin and a pale band on the tail stock (bowhead markings).
    auto& ch = m.ellipsoid({0, -.15f, .72f}, {.17f, .1f, .16f}, 0, P(chin), 0); ch.paintOnly = true; ch.priority = .01f;
    auto& tb = m.ellipsoid({0, .0f, -.44f}, {.2f, .2f, .05f}, 1, P(band), 0); tb.paintOnly = true; tb.priority = .01f;
    // The smiling mouth line: from the snout tip, arching up, then down under the eye.
    for (int sd = -1; sd <= 1; sd += 2) {
        const V3 pts[] = {{0, .045f, .84f}, {sd * .1f, .06f, .74f}, {sd * .165f, .055f, .6f}, {sd * .2f, .02f, .45f}, {sd * .195f, -.035f, .33f}};
        for (int k = 0; k < 4; k++) {
            auto& c = m.capsule(pts[k], pts[k + 1], .0075f, .0075f, 0, P(line), 0); c.paintOnly = true; c.priority = .02f;
        }
    }
    // Paddle flippers, angled down and back.
    for (int sd = -1; sd <= 1; sd += 2)
        m.ellipsoid({sd * .25f, -.13f, .24f}, {.15f, .026f, .07f}, 0, P(body), .03f, Q::ry(sd * .5f) * Q::rz(-sd * .45f));
    // Tail stock tapering to a narrow caudal peduncle keel, then broad, swept, pointed cetacean flukes with a central V-notch!
    m.capsule({0, 0, -.28f}, {0, .018f, -.74f}, .19f, .048f, 1, P(body), .1f * bl, 2).noiseAmp = clay;
    for (int sd = -1; sd <= 1; sd += 2) {
        // Swept convex leading-edge spar from peduncle out to pointed wingtip (~4.3 m world wingspan)
        m.capsule({0, .018f, -.72f}, {sd * .22f, .020f, -.78f}, .044f, .030f, 3, P(body), .028f);
        m.capsule({sd * .22f, .020f, -.78f}, {sd * .43f, .022f, -.91f}, .030f, .011f, 3, P(body), .022f);
        // Inner & outer hydrofoil fluke blade chord tapering thin toward trailing edge and wingtips
        m.ellipsoid({sd * .15f, .019f, -.805f}, {.16f, .019f, .068f}, 3, P(body), .026f, Q::ry(sd * .34f));
        m.ellipsoid({sd * .30f, .021f, -.865f}, {.14f, .014f, .048f}, 3, P(body), .020f, Q::ry(sd * .48f));
    }
    // Crisp central V-notch along the trailing edge midline between the left & right fluke lobes
    {
        auto& notch = m.ellipsoid({0, .020f, -.895f}, {.026f, .045f, .055f}, 3, P(body), .010f);
        notch.subtract = true;
    }
    // Speckles on the chin.
    m.painter = [](V3 p, V3, const Paint& base) {
        if (base.color.x < .8f) return base;
        float n = noise2(p.x * 95 + p.z * 37, p.y * 95 + p.z * 61, 23);
        Paint q = base; if (n > .62f) q.color = base.color * .55f; return q;
    };
    MeshData mesh = polygonize(m);

    // Friendly eyes just above the mouth corner (rigid on the body bone).
    MeshData eyes;
    for (int sd = -1; sd <= 1; sd += 2) {
        V3 c{sd * .2f, .035f, .35f};
        float r = mini ? .016f : .02f;
        if (!mini) {
            eyes.sphere(M4::trs(c, {}, {r * .55f, r, r * 1.1f}), {rgb(0xf4f2ee), M_EYE}, 12, 8);
            eyes.sphere(M4::trs(c + V3{sd * r * .35f, 0, r * .2f}, {}, V3{.38f, .7f, .7f} * r), {rgb(0x15110f), M_EYE}, 10, 8);
            eyes.sphere(M4::trs(c + V3{sd * r * .52f, r * .35f, r * .45f}, {}, V3{1, 1, 1} * (r * .22f)), {{3, 3, 3}, M_LAMP}, 6, 4);
        } else {
            eyes.sphere(M4::trs(c, {}, {r * .5f, r * .8f, r * .8f}), {rgb(0x0c0a09), M_GLOSSY}, 10, 8);  // glass bead
        }
    }
    appendRigid(mesh, eyes, 0);
    // Skin every vertex along the spine by its z (the SDF's per-primitive bones are replaced).
    for (auto& v : mesh.v) {
        int k; float f; whaleSkin(v.p[2], k, f);
        uint8_t wf = uint8_t(std::lround(f * 255));
        v.b[0] = uint8_t(k); v.b[1] = uint8_t(k + 1); v.b[2] = v.b[3] = 0;
        v.w[0] = uint8_t(255 - wf); v.w[1] = wf; v.w[2] = v.w[3] = 0;
    }
    mesh.computeBounds();
    return mesh;
}

} // namespace wp
