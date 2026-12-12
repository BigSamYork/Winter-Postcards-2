#pragma once
// Implicit-surface ("SDF") modeller used for every character body. Primitives are
// smooth-unioned, polygonised with surface nets, and skinned automatically: each
// primitive belongs to a bone, and vertex weights come from a soft-min over the
// primitives' distances. Paint (colour + material) comes from the nearest primitive.
#include "../render/mesh.hpp"
#include <vector>
#include <functional>

namespace wp {

struct SdfPrim {
    enum Kind : uint8_t { Capsule, Ellipsoid, RoundBox, Torus, Cone, Column } kind = Capsule;
    V3 a{}, b{};          // capsule/cone endpoints; ellipsoid/box/torus/column centre = a
    float ra = .05f, rb = .05f;  // capsule radii at a and b; column: length of the straight part (ra), taper at its end (rb)
    V3 radii{.1f, .1f, .1f};      // ellipsoid radii / box half extents (round = ra) / torus (R = radii.x, r = radii.y)
    Q rot{};              // orientation for ellipsoid / box / torus
    float blend = .02f;   // smooth-union radius with what came before
    int bone = 0, bone2 = -1;  // bone2: capsule weights slide from bone (at a) to bone2 (at b)
    Paint paint{};
    float priority = 0;   // paint bias: higher wins near ties (metres)
    bool subtract = false;
    bool paintOnly = false;  // affects colour but not shape (e.g. stripes, cheeks)
    float noiseAmp = 0;   // surface irregularity (clay lumps)
    bool exclusive = false;  // vertices painted by this prim are skinned to its bone only
};

struct SdfModel {
    std::vector<SdfPrim> prims;
    float cell = .012f;
    float weightSharpness = 1.f / .018f;
    // Optional fine detail painter (bind-space position, normal, base paint) -> paint.
    std::function<Paint(V3, V3, const Paint&)> painter;
    // Convenience builders
    SdfPrim& capsule(V3 a, V3 b, float ra, float rb, int bone, Paint p, float blend = .02f, int bone2 = -1);
    SdfPrim& cone(V3 a, V3 b, float ra, float rb, int bone, Paint p, float blend = .02f, int bone2 = -1, float round = .008f);
    SdfPrim& ellipsoid(V3 c, V3 r, int bone, Paint p, float blend = .02f, Q rot = {});
    SdfPrim& box(V3 c, V3 half, float round, int bone, Paint p, float blend = .01f, Q rot = {});
    SdfPrim& torus(V3 c, float R, float r, int bone, Paint p, float blend = .01f, Q rot = {});
    // An ellipsoid whose lower half continues straight down for `length` (a bob, a hood), narrowing by `taper`
    // (a fraction of its radii) toward the end.
    SdfPrim& column(V3 c, V3 r, float length, float taper, int bone, Paint p, float blend = .01f, Q rot = {});
};

// Polygonises the model in bind space and returns a skinned mesh (bone indices < 255).
MeshData polygonize(const SdfModel& m);
// Level-of-detail builds (src/art/actors.cpp, Library::actor lod > 0) coarsen every polygonize on this thread by this
// factor (1: the cell each model asks for).
extern thread_local float gSdfCellScale;

// The model's signed distance at p (bind space), for placing accessories on its surface.
float sdfEval(const SdfModel& m, V3 p);
// Moves p onto the model's surface, then `offset` metres out along the surface normal (returned in nOut).
V3 sdfProject(const SdfModel& m, V3 p, float offset = 0, V3* nOut = nullptr);

// Rigid accessory geometry attached to a single bone, appended to a skinned mesh.
void appendRigid(MeshData& dst, const MeshData& part, int bone);

} // namespace wp
