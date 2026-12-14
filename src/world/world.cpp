#include "world.hpp"
#include "glacier.hpp"
#include "whale.hpp"
#include "../motion/sled_hill.hpp"
#include "../art/actors.hpp"
#include "../art/characters.hpp"
#include "../art/whale_model.hpp"
#include "../core/random.hpp"
#include "../render/backdrop.hpp"
#include <set>
#include <tuple>

namespace wp {

bool gSetStudy = false;

namespace {
// Real-time deterministic 3D snow footsteps for High fidelity: tracks actual planted boot soles, Yeti feet,
// polar-bear paws, and cloven hooves across snow-covered walkable terrain, with raised sunlit snow lips and
// gradual snowfall fill-in.
enum class FootKind : uint8_t { BootLeft = 0, BootRight = 1, YetiLeft = 2, YetiRight = 3, BearPaw = 4, Hoof = 5 };

struct SnowPrint {
    V3 pos{};
    V3 nrm{0, 1, 0};
    float yaw = 0.f;
    float scale = 1.f;
    float born = 0.f;
    FootKind kind = FootKind::BootLeft;
};

struct LimbTrack {
    V3 lastPos{};
    V3 lastStamp{1e9f, 1e9f, 1e9f};
    V3 lastRoot{};
    bool valid = false;
};

bool isSnowWalkablePlate(int plate, int story) {
    if (story == int(Story::Rink) || story == int(Story::ShoreSkate) || story == int(Story::SkiHill) || story == int(Story::Workshop))
        return false;
    switch (plate) {
    case 2: case 4: case 10: case 11: case 22: case 23: case 24: case 25: case 26: case 28: case 29: case 30: case 31:
        return true;
    default:
        return false;
    }
}

bool isSnowPoint(int plate, int story, float x, float z, const Lens& lens) {
    if (z > -1.1f || z < -46.f) return false;
    if (plate == 11 || plate == 25) {
        V3 vanish = lens.ground(611.f, std::max(lens.horizon + 8.f, 405.f));
        float cx = vanish.x * (z / vanish.z);
        float dx = std::fabs(x - cx);
        if (plate == 11) return (dx >= 4.55f && dx <= 6.55f) || dx >= 9.55f;
        return dx <= 6.45f || dx >= 9.55f;
    }
    if (plate == 22) {
        float d = -z;
        float px = 640.f + x * lens.focal / std::max(d, .5f);
        float shore = mix(7.3f, 11.1f, smoothstep(0.f, 800.f, px));
        return d < shore;
    }
    if (plate == 23) return -z < 16.5f && x < 12.f;
    if (plate == 24) {
        float trackZ = lens.ground(640.f, 456.f).z;
        return std::fabs(z - trackZ) > 0.75f;
    }
    if (plate == 30) {
        float dx = (x + .1f) / 5.35f, dz = (z + 7.6f) / 2.75f;
        return dx * dx + dz * dz >= 1.f;
    }
    (void)story;
    return true;
}

float snowGroundAt(const SetData& S, int plate, int story, float x, float z, V3& outN) {
    if (plate == 26 && story == int(Story::Sled)) {
        outN = sledSlopeNormal(x, z);
        return sledSlopeY(x, z);
    }
    float y = S.sampleGround(x, z, outN);
    return std::max(y, -0.05f);
}

void stampSnowOval(MeshData& m, V3 c, V3 fwd, V3 side, V3 gn, float rx, float rz, float fade, int segs, float waistPinch, float toeCurve) {
    const V3 snow{0.93f, 0.95f, 0.98f};
    const V3 cavity = mix(snow, snow * V3{.32f, .43f, .64f}, .95f * fade);
    const V3 wall   = mix(snow, snow * V3{.42f, .52f, .71f}, .88f * fade);
    const V3 lipCol = snow * (1.f + .08f * fade);

    auto contour = [&](float ang, float radialScale, float& outX, float& outZ) {
        float sa = std::sin(ang), ca = std::cos(ang); // ca > 0: toe (+fwd), ca < 0: heel (-fwd)
        float pinch = 1.f - waistPinch * std::exp(-ca * ca * 4.5f);
        float fore = ca > 0.f ? (1.f + .10f * ca) : (1.f - .08f * (-ca));
        outX = (sa * rx * pinch * fore + toeCurve * rx * std::max(0.f, ca) * ca) * radialScale;
        outZ = (ca * rz) * radialScale;
    };

    // Sit cleanly above exact sampled snow terrain while remaining flush under soles/paws/hooves.
    uint32_t ctr = m.add(c + gn * .020f, gn, {cavity, M_SNOW});
    uint32_t r0 = uint32_t(m.v.size());
    for (int k = 0; k < segs; k++) {
        float a = TAU * float(k) / float(segs), lx, lz;
        contour(a, 0.74f, lx, lz);
        V3 outDir = normalize(side * std::sin(a) + fwd * std::cos(a));
        V3 p = c + side * lx + fwd * lz + gn * .021f;
        V3 n = normalize(gn - outDir * (.58f * fade));
        m.add(p, n, {wall, M_SNOW});
    }
    uint32_t r1 = uint32_t(m.v.size());
    for (int k = 0; k < segs; k++) {
        float a = TAU * float(k) / float(segs), lx, lz;
        contour(a, 1.08f, lx, lz);
        V3 outDir = normalize(side * std::sin(a) + fwd * std::cos(a));
        V3 p = c + side * lx + fwd * lz + gn * (.019f + .020f * fade);
        V3 n = normalize(gn + outDir * (.56f * fade));
        m.add(p, n, {lipCol, M_SNOW});
    }
    uint32_t r2 = uint32_t(m.v.size());
    for (int k = 0; k < segs; k++) {
        float a = TAU * float(k) / float(segs), lx, lz;
        contour(a, 1.38f, lx, lz);
        V3 p = c + side * lx + fwd * lz + gn * .011f;
        m.add(p, gn, {snow, M_SNOW});
    }
    for (int k = 0; k < segs; k++) {
        uint32_t k1 = uint32_t((k + 1) % segs);
        uint32_t uk = uint32_t(k);
        m.tri(ctr, r0 + uk, r0 + k1);
        m.quad(r0 + uk, r1 + uk, r1 + k1, r0 + k1);
        m.quad(r1 + uk, r2 + uk, r2 + k1, r1 + k1);
    }
}

void buildFootprintMesh(MeshData& m, const std::vector<SnowPrint>& prints, float nowT, float maxAge) {
    m.v.clear(); m.i.clear();
    for (const auto& pr : prints) {
        float age = nowT - pr.born;
        if (age < -0.05f || age >= maxAge) continue;
        float fade = (1.f - smoothstep(maxAge * .45f, maxAge, std::max(0.f, age)));
        if (fade <= 0.02f) continue;
        V3 gn = pr.nrm;
        V3 rawF{std::sin(pr.yaw), 0.f, std::cos(pr.yaw)};
        V3 fwd = normalize(rawF - gn * dot(rawF, gn) + V3{0.f, 0.f, 1e-6f});
        V3 side = normalize(cross(gn, fwd));
        float s = pr.scale * 1.12f;
        switch (pr.kind) {
        case FootKind::BootLeft:
        case FootKind::BootRight: {
            float curve = pr.kind == FootKind::BootLeft ? -.12f : .12f;
            stampSnowOval(m, pr.pos, fwd, side, gn, .054f * s, .125f * s, fade, 10, .20f, curve);
            break;
        }
        case FootKind::YetiLeft:
        case FootKind::YetiRight: {
            float sgn = pr.kind == FootKind::YetiLeft ? -1.f : 1.f;
            stampSnowOval(m, pr.pos, fwd, side, gn, .098f * s, .188f * s, fade, 10, .16f, .08f * sgn);
            for (int t = 0; t < 4; t++) {
                float u = (float(t) / 3.f) * 2.f - 1.f;
                V3 tp = pr.pos + fwd * ((.218f - .022f * u * u) * s) + side * (u * .076f * s);
                stampSnowOval(m, tp, fwd, side, gn, .021f * s, .027f * s, fade * .9f, 6, 0.f, 0.f);
            }
            break;
        }
        case FootKind::BearPaw: {
            stampSnowOval(m, pr.pos, fwd, side, gn, .092f * s, .086f * s, fade, 9, .05f, 0.f);
            for (int t = 0; t < 4; t++) {
                float u = (float(t) / 3.f) * 2.f - 1.f;
                V3 tp = pr.pos + fwd * ((.115f - .018f * u * u) * s) + side * (u * .070f * s);
                stampSnowOval(m, tp, fwd, side, gn, .022f * s, .029f * s, fade * .9f, 6, 0.f, 0.f);
            }
            break;
        }
        case FootKind::Hoof: {
            for (float hs : {-1.f, 1.f}) {
                V3 hp = pr.pos + side * (hs * .026f * s);
                stampSnowOval(m, hp, fwd, side, gn, .026f * s, .062f * s, fade, 7, 0.f, hs * -.10f);
            }
            break;
        }
        }
    }
    if (!m.v.empty()) m.computeBounds();
}
} // namespace

struct World::FootprintState {
    struct Slot {
        int story = -1, plate = -1;
        uint32_t seed = 0;
        int bearTag = -999, yetiTag = -999;
        double simTime = -1e9;
        uint64_t lastUse = 0;
        int lastFadeTick = -999999;
        size_t lastUploadedCount = 0;
        std::map<uint64_t, LimbTrack> limbs;
        std::vector<SnowPrint> prints;
        GpuMesh mesh;
        ~Slot() { mesh.release(); }
    };
    Slot slots[4];
    uint64_t useClock = 0;
    ChoreoOut scratch;

    void stepChoreo(Slot& sl, const SetData& S, const ChoreoOut& co, int plate, int story, double t, double dt) {
        const Lens& lens = co.lens;
        for (const auto& a : co.actors) {
            if (a.opacity <= 0.05f || a.air > 0.02f) continue;
            bool humanBiped = false, yetiBiped = false, quad = false, horseHooves = false;
            if (a.group == ActorGroup::Cast) {
                if (a.model <= 8 || (a.model >= 22 && a.model <= 24)) humanBiped = true;
                else if (a.model == 13 || a.model == 31) quad = true;
            } else if (a.group == ActorGroup::Village) {
                if ((a.model >= 26 && a.model <= 29) || a.model == 34 || a.model == 35) humanBiped = true;
                else if (a.model == 9) horseHooves = true;
            } else if (a.group == ActorGroup::Workshop) {
                if (a.model <= 1 || a.model == 3) humanBiped = true;
            } else if (a.group == ActorGroup::Wildlife) {
                if (a.model == 4) yetiBiped = true;
                else if (a.model <= 3) quad = true;
            }
            if (!humanBiped && !yetiBiped && !quad && !horseHooves) continue;

            // Note: actors on flat ground stand on y = 0 even where non-trodden snow drifts rise slightly;
            // on sloped terrain (Plate 26 Sled) root follows snowGroundAt.
            V3 rootN; float rootGy = (plate == 26 && story == int(Story::Sled)) ? snowGroundAt(S, plate, story, a.world.x, a.world.z, rootN) : 0.f;
            if (std::fabs(a.world.y - rootGy) > 0.35f) continue;

            const auto& b = bindOf(a.group, a.model);
            uint64_t baseKey = (uint64_t(int(a.group)) << 44) | (uint64_t(a.model) << 24) | (uint64_t(a.member) << 4);

            auto processLimb = [&](int limbIdx, V3 soleW, float footYaw, FootKind kind, float footScale, float minStep) {
                float refY = (plate == 26 && story == int(Story::Sled)) ? sledSlopeY(soleW.x, soleW.z) : 0.f;
                float h = soleW.y - refY;
                auto& tr = sl.limbs[baseKey | uint64_t(limbIdx)];
                if (tr.valid && dt > 1e-4) {
                    V3 dRoot = a.world - tr.lastRoot;
                    V3 dFoot = soleW - tr.lastPos;
                    float flatFoot = dist2D(soleW, tr.lastPos);
                    float flatRoot = dist2D(a.world, tr.lastRoot);
                    // Ignore carried passengers whose feet translate rigidly with root.
                    bool carried = flatRoot > .005f && dist2D(dFoot, dRoot) < .0035f;
                    float speed = flatFoot / float(dt);
                    if (!carried && h < 0.042f * a.scale && h > -0.14f && speed < 0.52f &&
                        dist2D(soleW, tr.lastStamp) > minStep && isSnowPoint(plate, story, soleW.x, soleW.z, lens)) {
                        V3 gn; float gy = snowGroundAt(S, plate, story, soleW.x, soleW.z, gn);
                        SnowPrint sp;
                        sp.pos = {soleW.x, gy, soleW.z};
                        sp.nrm = gn;
                        sp.yaw = footYaw;
                        sp.scale = footScale;
                        sp.born = float(t);
                        sp.kind = kind;
                        sl.prints.push_back(sp);
                        tr.lastStamp = soleW;
                    }
                }
                tr.lastPos = soleW;
                tr.lastRoot = a.world;
                tr.valid = true;
            };

            if (yetiBiped) {
                // Wildlife rig (rigs.inc): b[5] and b[8] are left and right ankles; foot pads sit +0.08 m forward (+z) of ankle!
                V3 ptL{b[5].x, 0.f, b[5].z + .080f};
                V3 ptR{b[8].x, 0.f, b[8].z + .080f};
                V3 pL = a.point(ptL, 5), tL = a.point(ptL + V3{0, 0, .10f}, 5);
                V3 pR = a.point(ptR, 8), tR = a.point(ptR + V3{0, 0, .10f}, 8);
                float yawL = std::atan2(tL.x - pL.x, tL.z - pL.z);
                float yawR = std::atan2(tR.x - pR.x, tR.z - pR.z);
                processLimb(0, pL, yawL, FootKind::YetiLeft, a.scale, 0.16f * a.scale);
                processLimb(1, pR, yawR, FootKind::YetiRight, a.scale, 0.16f * a.scale);
            } else if (humanBiped) {
                // Human & Elf boot mesh center (characters.cpp:1114): midpoint of ankle & sole + 0.012 m forward on bones 5 & 11.
                V3 ptL{(b[5].x + b[17].x) * .5f, b[17].y, (b[5].z + b[17].z) * .5f + .012f};
                V3 ptR{(b[11].x + b[18].x) * .5f, b[18].y, (b[11].z + b[18].z) * .5f + .012f};
                V3 pL = a.point(ptL, 5), tL = a.point(ptL + V3{0, 0, .08f}, 5);
                V3 pR = a.point(ptR, 11), tR = a.point(ptR + V3{0, 0, .08f}, 11);
                float yawL = std::atan2(tL.x - pL.x, tL.z - pL.z);
                float yawR = std::atan2(tR.x - pR.x, tR.z - pR.z);
                float fScale = a.scale * (b[2].y < 1.3f ? 0.74f : 1.0f);
                float minStep = 0.15f * fScale;
                processLimb(0, pL, yawL, FootKind::BootLeft, fScale, minStep);
                processLimb(1, pR, yawR, FootKind::BootRight, fScale, minStep);
            } else if (quad) {
                bool isBear = (a.group == ActorGroup::Wildlife && a.model <= 1);
                bool isSheep = (a.group == ActorGroup::Cast && a.model == 13);
                bool isDonkey = (a.group == ActorGroup::Cast && a.model == 31);
                FootKind fk = isBear ? FootKind::BearPaw : FootKind::Hoof;
                float fScale = a.scale * (isSheep ? 0.65f : (isBear && a.model == 1) ? 0.68f : 1.0f);
                for (int k = 0; k < 4; k++) {
                    int bn = 5 + k * 3;
                    V3 bs = isSheep  ? V3{b[size_t(bn)].x + .013f, 0.f, b[size_t(bn)].z}
                          : isBear   ? V3{b[size_t(bn)].x, 0.f, b[size_t(bn)].z + .045f}
                          : isDonkey ? V3{b[size_t(bn)].x, 0.f, b[size_t(bn)].z + .015f}
                                     : V3{b[size_t(bn)].x, 0.f, b[size_t(bn)].z + .026f};
                    V3 fwdOff = isSheep ? V3{.08f, 0.f, 0.f} : V3{0.f, 0.f, .08f};
                    V3 pw = a.point(bs, bn), tw = a.point(bs + fwdOff, bn);
                    float qYaw = std::atan2(tw.x - pw.x, tw.z - pw.z);
                    processLimb(k, pw, qYaw, fk, fScale, 0.14f * fScale);
                }
            } else if (horseHooves) {
                // Village Horse (model 9, +x forward): hooves on bones 7..10.
                for (int k = 0; k < 4; k++) {
                    int bn = 7 + k;
                    V3 bs{b[size_t(bn)].x + .018f, 0.f, b[size_t(bn)].z};
                    V3 pw = a.point(bs, bn), tw = a.point(bs + V3{.08f, 0.f, 0.f}, bn);
                    float hYaw = std::atan2(tw.x - pw.x, tw.z - pw.z);
                    processLimb(k, pw, hYaw, FootKind::Hoof, a.scale * 1.25f, 0.18f * a.scale);
                }
            }
        }
    }

    const GpuMesh* update(Gpu& gpu, const SetData& S, const PostcardIn& in, double t, const ChoreoOut& liveCo, float snowfall) {
        if (!isSnowWalkablePlate(in.plate, in.story)) return nullptr;
        int bTag = in.bearStart < 0 ? -1 : int(std::lround(in.bearStart * 10.0));
        int yTag = in.yetiStart < 0 ? -1 : int(std::lround(in.yetiStart * 10.0));
        Slot* sl = nullptr;
        for (auto& s : slots) {
            if (s.story == in.story && s.plate == in.plate && s.seed == in.seed && s.bearTag == bTag && s.yetiTag == yTag) {
                sl = &s; break;
            }
        }
        if (!sl) {
            sl = &slots[0];
            for (auto& s : slots) if (s.lastUse < sl->lastUse) sl = &s;
            sl->story = in.story; sl->plate = in.plate; sl->seed = in.seed;
            sl->bearTag = bTag; sl->yetiTag = yTag;
            sl->simTime = -1e9; sl->limbs.clear(); sl->prints.clear();
            sl->lastFadeTick = -999999; sl->lastUploadedCount = 0;
        }
        sl->lastUse = ++useClock;

        const float maxAge = mix(62.f, 32.f, sat(snowfall));
        const double stepDt = 1.0 / 24.0;
        bool changed = false;

        if (t < sl->simTime - 0.25 || t - sl->simTime > 6.0) {
            sl->limbs.clear(); sl->prints.clear();
            double t0 = std::max(0.0, t - 26.0);
            ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.seed = in.seed;
            ci.bearStart = in.bearStart; ci.yetiStart = in.yetiStart;
            double prev = t0;
            for (double ts = t0; ts < t - 1e-4; ts += stepDt) {
                ci.time = ts; choreograph(ci, scratch);
                stepChoreo(*sl, S, scratch, in.plate, in.story, ts, ts > t0 ? (ts - prev) : stepDt);
                prev = ts;
            }
            stepChoreo(*sl, S, liveCo, in.plate, in.story, t, std::max(1.0 / 60.0, t - prev));
            sl->simTime = t;
            changed = true;
        } else if (t > sl->simTime + 0.03) {
            double dt = t - sl->simTime;
            if (dt > 0.12) {
                ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.seed = in.seed;
                ci.bearStart = in.bearStart; ci.yetiStart = in.yetiStart;
                double prev = sl->simTime;
                for (double ts = sl->simTime + stepDt; ts < t - 1e-4; ts += stepDt) {
                    ci.time = ts; choreograph(ci, scratch);
                    stepChoreo(*sl, S, scratch, in.plate, in.story, ts, ts - prev);
                    prev = ts;
                }
                stepChoreo(*sl, S, liveCo, in.plate, in.story, t, std::max(1e-3, t - prev));
            } else {
                stepChoreo(*sl, S, liveCo, in.plate, in.story, t, dt);
            }
            sl->simTime = t;
        }

        // Prune expired prints and cap count so long holds stay bounded.
        size_t before = sl->prints.size();
        sl->prints.erase(std::remove_if(sl->prints.begin(), sl->prints.end(),
            [&](const SnowPrint& p) { return float(t) - p.born >= maxAge; }), sl->prints.end());
        if (sl->prints.size() > 360) {
            sl->prints.erase(sl->prints.begin(), sl->prints.begin() + ptrdiff_t(sl->prints.size() - 360));
        }
        if (sl->prints.size() != before || sl->prints.size() != sl->lastUploadedCount) changed = true;

        int fadeTick = int(std::floor(t * 3.0));
        if (fadeTick != sl->lastFadeTick) { changed = true; sl->lastFadeTick = fadeTick; }

        if (sl->prints.empty()) return nullptr;
        if (changed || sl->mesh.count == 0) {
            MeshData md;
            buildFootprintMesh(md, sl->prints, float(t), maxAge);
            sl->lastUploadedCount = sl->prints.size();
            if (md.i.empty()) { sl->mesh.release(); return nullptr; }
            sl->mesh.upload(gpu, md);
        }
        return sl->mesh.count ? &sl->mesh : nullptr;
    }
};

// Progressive snow runner & toboggan-slat tracks carved behind EVERY moving sled & cutter across all quality modes!
struct World::SledTrackState {
    struct Knot { V3 pos; V3 side; float scale = 1.f; float born = 0.f; };
    struct Stroke { bool cutter = false; std::vector<Knot> pts; };
    struct Tracker { V3 lastPos{1e9f, 1e9f, 1e9f}; int strokeIdx = -1; };
    struct Slot {
        int story = -1, plate = -1;
        uint32_t seed = 0;
        double simTime = -1e9;
        uint64_t lastUse = 0;
        int lastTick = -999999;
        std::map<uint32_t, Tracker> active;
        std::vector<Stroke> strokes;
        GpuMesh mesh;
        ~Slot() { mesh.release(); }
    };
    Slot slots[4];
    uint64_t useClock = 0;
    ChoreoOut scratch;

    static bool mayHaveSleds(int plate, int story) {
        return plate == 26 || plate == 24 || plate == 29;
        (void)story;
    }

    void stepChoreo(Slot& sl, const ChoreoOut& co, int plate, int story, double t) {
        for (const auto& a : co.actors) {
            if (a.opacity <= 0.05f || a.group != ActorGroup::Village) continue;
            if (a.model != 10 && a.model != 11) continue; // 10 = Cutter, 11 = Toboggan
            bool isCut = (a.model == 10);
            float refY = (plate == 26 && story == int(Story::Sled)) ? sledSlopeY(a.world.x, a.world.z) : 0.f;
            if (std::fabs(a.world.y - refY) > 0.30f) continue;
            if (a.world.z > -1.0f || a.world.z < -52.f || std::fabs(a.world.x) > 36.f) continue;

            uint32_t key = (a.model << 8) | (a.member & 255u);
            auto& tr = sl.active[key];
            float d = dist2D(a.world, tr.lastPos);
            // Break stroke cleanly when a sled wraps off-screen back to the top of the run.
            if (tr.strokeIdx < 0 || d > 1.85f) {
                tr.strokeIdx = int(sl.strokes.size());
                sl.strokes.push_back({isCut, {}});
                d = 999.f;
            }
            auto& st = sl.strokes[size_t(tr.strokeIdx)];
            if (st.pts.empty() || d >= 0.24f) {
                // Toboggan & Cutter meshes are rotated by ry(PI/2) in actors.cpp, so local +X is forward:
                // world forward is {cos(yaw), 0, -sin(yaw)}, and lateral side across the runners is {sin(yaw), 0, cos(yaw)}!
                V3 side{std::sin(a.yaw), 0.f, std::cos(a.yaw)};
                if (!st.pts.empty()) {
                    V3 move = a.world - st.pts.back().pos;
                    float ml = std::hypot(move.x, move.z);
                    if (ml > 0.04f) {
                        V3 mSide{-move.z / ml, 0.f, move.x / ml};
                        if (dot(mSide, side) < 0.f) mSide = mSide * -1.f;
                        side = normalize(mix(side, mSide, 0.65f));
                    }
                }
                st.pts.push_back({a.world, side, a.scale, float(t)});
                tr.lastPos = a.world;
            }
        }
    }

    void buildMesh(MeshData& m, const SetData& S, int plate, int story, const std::vector<Stroke>& strokes, float nowT, float maxAge) {
        m.v.clear(); m.i.clear();
        const V3 snow{0.93f, 0.95f, 0.98f};
        auto addStrip = [&](const std::vector<Knot>& pts, float latOff, float halfW, float yLift, V3 baseCol, float nTilt) {
            if (pts.size() < 2) return;
            uint32_t v0 = uint32_t(m.v.size());
            int valid = 0;
            for (size_t k = 0; k < pts.size(); ++k) {
                const auto& kn = pts[k];
                float age = nowT - kn.born;
                float fade = (age >= maxAge) ? 0.f : (1.f - smoothstep(maxAge * .52f, maxAge, std::max(0.f, age)));
                // Taper softly at the very start of a stroke
                float endTaper = smoothstep(0.f, 2.f, float(k));
                fade *= endTaper;
                V3 col = mix(snow, baseCol, fade);
                float off = latOff * kn.scale, hw = halfW * kn.scale;
                V3 pL = kn.pos + kn.side * (off - hw);
                V3 pR = kn.pos + kn.side * (off + hw);
                V3 nL, nR;
                pL.y = snowGroundAt(S, plate, story, pL.x, pL.z, nL) + yLift * (0.4f + 0.6f * fade);
                pR.y = snowGroundAt(S, plate, story, pR.x, pR.z, nR) + yLift * (0.4f + 0.6f * fade);
                nL = normalize(nL - kn.side * (nTilt * fade));
                nR = normalize(nR + kn.side * (nTilt * fade));
                m.add(pL, nL, {col, M_SNOW});
                m.add(pR, nR, {col, M_SNOW});
                valid++;
            }
            for (int k = 0; k + 1 < valid; ++k) {
                uint32_t i = v0 + uint32_t(k * 2);
                m.quad(i, i + 1, i + 3, i + 2);
            }
        };

        const V3 packed = snow * V3{.64f, .70f, .80f};
        const V3 deep   = snow * V3{.44f, .52f, .67f};
        const V3 lip    = snow * V3{1.06f, 1.06f, 1.05f};

        for (const auto& st : strokes) {
            if (st.pts.size() < 2) continue;
            if (nowT - st.pts.back().born >= maxAge) continue;
            if (st.cutter) {
                // Twin steel cutter runners at +/- 0.45 m: recessed groove + flanking sunlit snow lips!
                for (float sd : {-1.f, 1.f}) {
                    addStrip(st.pts, sd * .45f, .048f, .010f, deep, -.35f);
                    addStrip(st.pts, sd * .45f - .068f, .036f, .022f, lip, .38f);
                    addStrip(st.pts, sd * .45f + .068f, .036f, .022f, lip, .38f);
                }
            } else {
                // Toboggan compressed slat bed + twin outer runner skeg grooves + raised outer snow lips!
                addStrip(st.pts, 0.f, .215f, .009f, packed, 0.f);
                for (float sd : {-1.f, 1.f}) {
                    addStrip(st.pts, sd * .175f, .030f, .013f, deep, -.35f);
                    addStrip(st.pts, sd * .260f, .044f, .024f, lip, .42f);
                }
            }
        }
        if (!m.v.empty()) m.computeBounds();
    }

    const GpuMesh* update(Gpu& gpu, const SetData& S, const PostcardIn& in, double t, const ChoreoOut& liveCo, float snowfall) {
        if (!mayHaveSleds(in.plate, in.story)) return nullptr;
        Slot* sl = nullptr;
        for (auto& s : slots) {
            if (s.story == in.story && s.plate == in.plate && s.seed == in.seed) { sl = &s; break; }
        }
        if (!sl) {
            sl = &slots[0];
            for (auto& s : slots) if (s.lastUse < sl->lastUse) sl = &s;
            sl->story = in.story; sl->plate = in.plate; sl->seed = in.seed;
            sl->simTime = -1e9; sl->active.clear(); sl->strokes.clear(); sl->lastTick = -999999;
        }
        sl->lastUse = ++useClock;

        const float maxAge = mix(54.f, 28.f, sat(snowfall));
        const double stepDt = 1.0 / 15.0;
        bool changed = false;

        if (t < sl->simTime - 0.25 || t - sl->simTime > 6.0) {
            sl->active.clear(); sl->strokes.clear();
            // On Plate 26 Sled/Cutter (continuous periodic hill/road), simulate prior 14 s so earlier runs show softly;
            // on Plates 24 & 29 (one-pass guest crossings), start at 0 so tracks never precede the arriving sled!
            double minStart = (in.plate == 26) ? -14.0 : 0.0;
            double t0 = std::max(minStart, t - 24.0);
            ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.seed = in.seed;
            ci.bearStart = in.bearStart; ci.yetiStart = in.yetiStart;
            for (double ts = t0; ts < t - 1e-4; ts += stepDt) {
                ci.time = ts; choreograph(ci, scratch);
                stepChoreo(*sl, scratch, in.plate, in.story, ts);
            }
            stepChoreo(*sl, liveCo, in.plate, in.story, t);
            sl->simTime = t;
            changed = true;
        } else if (t > sl->simTime + 0.035) {
            if (t - sl->simTime > 0.14) {
                ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.seed = in.seed;
                ci.bearStart = in.bearStart; ci.yetiStart = in.yetiStart;
                for (double ts = sl->simTime + stepDt; ts < t - 1e-4; ts += stepDt) {
                    ci.time = ts; choreograph(ci, scratch);
                    stepChoreo(*sl, scratch, in.plate, in.story, ts);
                }
            }
            stepChoreo(*sl, liveCo, in.plate, in.story, t);
            sl->simTime = t;
            changed = true;
        }

        // Prune expired knots & empty strokes
        for (auto& st : sl->strokes) {
            while (!st.pts.empty() && float(t) - st.pts.front().born >= maxAge + 1.f)
                st.pts.erase(st.pts.begin());
        }
        int tick = int(std::floor(t * 12.0));
        if (tick != sl->lastTick) { sl->lastTick = tick; changed = true; }

        bool any = false;
        for (const auto& st : sl->strokes) if (st.pts.size() >= 2) { any = true; break; }
        if (!any) return nullptr;

        if (changed || sl->mesh.count == 0) {
            MeshData md;
            buildMesh(md, S, in.plate, in.story, sl->strokes, float(t), maxAge);
            if (md.i.empty()) { sl->mesh.release(); return nullptr; }
            sl->mesh.upload(gpu, md);
        }
        return sl->mesh.count ? &sl->mesh : nullptr;
    }
};

World::World(Gpu& g, Library& l) : gpu(g), lib(l), footprints(std::make_unique<FootprintState>()), sledTracks(std::make_unique<SledTrackState>()) {}
World::~World() = default;

float weatherSnow(double evening, uint32_t key) {
    double position = evening / 72.; int64_t slot = int64_t(std::floor(position)); float f = ease(float(position - double(slot)));
    auto density = [&](int64_t k) { constexpr float v[] = {0, .13f, .33f, .61f, .95f, .43f}; return v[shuffleKey(uint32_t(k) + key) % 6]; };
    return mix(density(slot), density(slot + 1), f);
}

const SetData& World::set(int plate, int story, Style s, Quality q) {
    int variant = setVariant(plate, story);
    bool highSet = (q == Quality::High && plate == 13);
    std::string key = std::to_string(plate) + "/" + std::to_string(variant) + "/" + std::to_string(int(s)) + (highSet ? "/h1" : "");
    std::shared_ptr<SetSlot> slot;
    {
        std::lock_guard<std::mutex> l(setLock);
        auto& p = sets[key];
        if (!p) p = std::make_shared<SetSlot>();
        slot = p;
    }
    // Only callers of the same set wait for its build; others proceed.
    std::call_once(slot->once, [&] { slot->data = buildSet(plate, story, s, lib, gpu, highSet); });
    return *slot->data;
}

namespace {
// Level of detail of an actor's mesh (Library::actor): the coarse build once a 1.7 m figure at the actor's scale is
// under 100 picture pixels tall on Medium (always coarse on Low); lod 2 builds Ultra-High detailed sleds/cutters on High.
unsigned actorLod(const ActorDraw& a, const Lens& lens, Quality q = Quality::Medium) {
    if (q == Quality::High && a.group == ActorGroup::Village && (a.model == 10 || a.model == 11)) return 2u;
    if (q == Quality::Low) return 1u;
    V3 eye = lens.pos + V3{0, lens.eye, 0};
    float px = 1.7f * a.scale * lens.focal / std::max(length(a.world - eye), .1f);
    return px < 100.f ? 1u : 0u;
}
Lens setLens(const ChoreoOut& co, const SetData& S) {
    Lens l = co.lens;
    if (S.camPitch != 0 || S.camPos.y != 0) { l.pitch = S.camPitch; l.pos = S.camPos; }
    return l;
}
// Resolves the mesh each choreographed actor is drawn with (shared by compose and prepare): wildlife members are their
// own meshes, and Claudia's streak colour is chosen per visit (claudiaStreak).
struct MeshRef { ActorGroup g; unsigned model, variant, body; };
unsigned meshVariant(const ActorDraw& a, uint32_t seed) {
    if (a.group == ActorGroup::Wildlife) return a.member;
    if (a.group == ActorGroup::Cast && a.model == 7) return claudiaStreak(seed);
    return 0;
}
template <class F> void forEachMeshActor(const ChoreoOut& co, uint32_t seed, F&& f) {
    unsigned lastBody = 0;
    for (auto& a : co.actors) {
        if (a.group == ActorGroup::Cast && a.model <= 8) lastBody = a.model;
        if (isParticleActor(a.group, a.model)) continue;
        MeshRef r{a.group, a.model, meshVariant(a, seed), (a.group == ActorGroup::Cast && a.model >= 200) ? lastBody : 0u};
        f(a, r);
    }
}
} // namespace

// Desert canyon fires sit on bare sand: their ring stones carry no snow.
static const GpuMesh* firePit(Library& lib, int plate, Style style) {
    bool dry = (plate >= 5 && plate <= 9) || plate == 15 || plate == 18 || plate == 19;
    return dry ? lib.mesh("campfireDry", style, [](Style s) { return campfirePit(s, 5, 0); })
               : lib.mesh("campfire", style, [](Style s) { return campfirePit(s, 5); });
}

bool World::prepare(const PostcardIn& in, double from, double to, const std::atomic<bool>* cancel) {
    auto cancelled = [&] { return cancel && cancel->load(); };
    const SetData& sd = set(in.plate, in.story, in.style, in.quality);
    backdropTexture(gpu, sd.env.backdrop.id);
    firePit(lib, in.plate, in.style);
    if (in.plate == 23) lib.mesh("whale", in.style, buildWhale);
    if (in.plate == 21) {
        uint32_t tile = shuffleKey(in.seed ^ 0xc39d5a17u) % 12u;
        lib.mesh("townSign" + std::to_string(tile), in.style, [tile](Style) {
            MeshData m; m.signFace(M4{}, 1.33f, .32f, uint8_t(tile), false); m.computeBounds(); return m;
        });
    }
    if (in.plate == 26 && (in.story == int(Story::Cutter) || in.story == int(Story::Sled))) {
        // Prewarmed lazily on compose (fast tiny ribbon mesh).
    }
    if (in.plate == 20 || in.plate == 22 || in.plate == 24 || in.plate == 4 || in.plate == 26 || in.plate == 29) prewarmElfTree(lib, in.style);
    struct Key { int g; unsigned m, v, b, lod; bool operator<(const Key& o) const { return std::tie(g, m, v, b, lod) < std::tie(o.g, o.m, o.v, o.b, o.lod); } };
    std::set<Key> keys;
    ChoreoOut co; ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.seed = in.seed;
    double span = std::max(0.0, to - from), step = std::max(.25, span / 600.);
    // Base timeline, then with a bear call and a yeti call (the guests a viewer can summon).
    const double calls[3][2] = {{in.bearStart, in.yetiStart}, {from + .5, in.yetiStart}, {in.bearStart, from + .5}};
    for (auto& c : calls) {
        ci.bearStart = c[0]; ci.yetiStart = c[1];
        for (double t = from; t <= to + 1e-9; t += step) {
            if (cancelled()) return false;
            ci.time = t; choreograph(ci, co);
            const Lens lens = setLens(co, sd);
            forEachMeshActor(co, in.seed, [&](const ActorDraw& a, const MeshRef& r) {
                unsigned lod = actorLod(a, lens, in.quality);
                if (keys.insert({int(r.g), r.model, r.variant, r.body, lod}).second) lib.prewarmActor(r.g, r.model, in.style, r.variant, r.body, lod);
            });
        }
    }
    for (auto& k : keys) {
        if (cancelled()) return false;
        lib.actor(ActorGroup(k.g), k.m, in.style, k.v, k.b, k.lod);
    }
    return true;
}

namespace {
V3 fireWorld(const Lens& l, V3 fire, float& width) {
    V3 p = l.ground(fire.x, fire.y);
    float depth = -p.z;
    width = fire.z * 244.f * depth / l.focal;  // the original hearth print is 244 px wide at scale 1
    return p;
}
void addFire(FrameDesc& f, V3 p, float width, float t, uint32_t seed, const GpuMesh* pit, bool mini, Quality q) {
    float k = width / .85f;
    Instance i; i.world = M4::trs(p, Q::ry(hash01(seed) * 6), {k, k, k}); i.variation = .4f; f.add(pit, i);
    float flick = .53f * std::sin(7.17f * t + .35f * std::sin(1.37f * t)) + .30f * std::sin(10.83f * t + 1.3f) + .17f * std::sin(16.7f * t);
    f.lights.push_back({p + V3{0, .45f * k, 0}, 9 * k + 4, V3{2.6f, 1.2f, .35f} * (1.f + .18f * flick), .5f});
    if (q == Quality::High) {
        // Warm low snow-skirt bounce halo around the hearthstones.
        f.lights.push_back({p + V3{0, .18f * k, .35f * k}, 4.5f * k + 2.5f, V3{1.35f, .58f, .16f} * (1.f + .22f * flick), .4f});
    }
    // Flame sheets as layered glowing particles; embers and smoke above.
    const int nFlame = q == Quality::Low ? 10 : 26;
    const int nEmber = q == Quality::Low ? 2 : (q == Quality::High ? 12 : 6);
    const int nSmoke = q == Quality::Low ? 3 : 8;
    Rng r(seed);
    for (int n = 0; n < nFlame; n++) {
        float u = fract(t * (.9f + .4f * r.uni()) + r.uni());
        float x = r.range(-.18f, .18f) * k * (1 - u * .7f), z = r.range(-.12f, .12f) * k;
        float h = u * .55f * k * (1 + .2f * flick);
        Particle qp; qp.pos = p + V3{x + .05f * std::sin(t * 3 + n) * u * k, .05f * k + h, z};
        qp.size = (.11f - .07f * u) * k * (mini ? 1.2f : 1.f); qp.kind = 2;
        qp.color = mix(V3{2.4f, 1.6f, .55f}, V3{1.8f, .35f, .05f}, u) * 1.4f; qp.alpha = (1 - u) * .9f;
        f.particles.push_back(qp);
    }
    for (int n = 0; n < nEmber; n++) {
        float u = fract(t * .37f + n / float(nEmber));
        Particle e; e.pos = p + V3{std::sin(n * 2.3f + t) * .2f * k, .3f * k + u * 1.4f * k, std::cos(n * 1.7f) * .15f * k};
        e.size = .012f * k + .004f; e.kind = 1; e.color = V3{3.f, 1.f, .2f}; e.alpha = (1 - u); f.particles.push_back(e);
    }
    for (int n = 0; n < nSmoke; n++) {
        float u = fract(t * .12f + n / float(nSmoke));
        Particle s; s.pos = p + V3{.3f * u * k + .1f * std::sin(t + n), .7f * k + u * 2.4f * k, 0};
        s.size = (.15f + .5f * u) * k; s.kind = 3; s.color = V3{.35f, .33f, .32f}; s.alpha = .22f * (1 - u) * smooth(u * 5);
        f.particles.push_back(s);
    }
}
} // namespace

void World::compose(FrameDesc& f, const PostcardIn& in) {
    const bool mini = in.style == Style::Miniature;
    // Stop-motion: the miniature world is animated on twos (12 poses per second).
    double t = mini ? std::floor(in.time * 12.0 + 1e-6) / 12.0 : in.time;
    const SetData& S = set(in.plate, in.story, in.style, in.quality);
    ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.time = t; ci.seed = in.seed; ci.bearStart = in.bearStart; ci.yetiStart = in.yetiStart;
    ChoreoOut& co = lastChoreo; choreograph(ci, co);

    f.lens = co.lens; f.style = in.style; f.quality = in.quality; f.time = t; f.stepTime = float(t); f.fluidTime = float(in.time);
    if (S.camPitch != 0 || S.camPos.y != 0) { f.lens.pitch = S.camPitch; f.lens.pos = S.camPos; }
    const SetEnv& E = S.env;
    f.sky = E.sky; f.fog = E.fog; f.sunDir = normalize(E.sunDir); f.sunColor = E.sunColor; f.skyAmbient = E.skyAmb; f.groundAmbient = E.groundAmb;
    f.rimColor = E.rim;
    // In Low fidelity, Banff Avenue / Market (Plates 11 & 25) skips planar street reflections and caps point lights to 12,
    // so lift warm street-level ambient, moonlight fill, and pedestrian rim light so people are clearly visible!
    if (in.quality == Quality::Low && (in.plate == 11 || in.plate == 25)) {
        f.skyAmbient = {.27f, .26f, .34f};
        f.groundAmbient = {.30f, .24f, .19f};
        f.sunColor = {.98f, .88f, .78f};
        f.rimColor = {.88f, .76f, .66f};
    }
    f.reflections = E.reflections || (in.quality == Quality::High && E.highReflections);
    f.waterLevel = (E.reflections || in.quality != Quality::High || !E.highReflections) ? E.waterLevel : E.highWaterLevel;
    if (in.quality == Quality::Low) f.reflections = false;
    f.backdrop = E.backdrop;
    f.backdrop.focal = f.lens.focal; f.backdrop.horizon = f.lens.horizon;
    f.lights.clear();
    for (auto& l : S.lights) f.lights.push_back({l.pos, l.radius, l.color, l.flicker});
    if (in.quality == Quality::High) {
        for (auto& l : S.highLights) f.lights.push_back({l.pos, l.radius, l.color, l.flicker});
    }

    // Weather.
    float snow = weatherSnow(in.evening, in.showKey) * E.climate;
    f.snowfall = snow; f.wind = .25f + .2f * float(std::sin(in.evening * .05));
    f.fog.density *= 1.f + 1.3f * snow;
    if (E.aurora) {
        if (in.plate == 22) {
            int episode = int(std::floor(t / 46.)); float tau = float(t - 46. * episode);
            uint32_t k = shuffleKey(in.seed ^ uint32_t(episode) * 0x987b5a13u);
            float start = float((k >> 6) % 9), dur = 21.f + float((k >> 16) % 10);
            float gate = ease((tau - start) / 4.4f) * (1 - ease((tau - start - dur) / 4.8f));
            f.sky.aurora = (k % 5 == 0 ? 0.f : gate) * (.67f + .23f * float(std::sin(in.evening * .37)) + .1f * float(std::sin(in.evening * 1.58)));
        } else f.sky.aurora = .77f + .22f * float(std::sin(in.evening * .081));
    }
    // Random realistic shooting stars across ALL nighttime scenes (rarer, slower, longer lingering trail).
    f.sky.meteor = -1.f;
    if (E.night || E.sky.stars >= 0.10f) {
        constexpr double kMeteorWindow = 40.0;
        int slot = int(std::floor(std::max(0.0, in.time) / kMeteorWindow));
        uint32_t mh = shuffleKey(in.seed ^ uint32_t(slot + 1) * 0x6c8e9cf5u ^ uint32_t(in.plate) * 0x27d4eb2du);
        if ((mh % 100u) < 28u) {
            double onset = slot * kMeteorWindow + 4.0 + hash01(mh ^ 0x11u) * 28.0;
            // On High fidelity, extend window to ~6 s so the glowing spark trail lingers for several seconds!
            double dur = (in.quality == Quality::High)
                ? (5.40 + hash01(mh ^ 0x22u) * 1.20)
                : (1.65 + hash01(mh ^ 0x22u) * 0.55);
            double prog = (in.time - onset) / dur;
            if (prog >= 0.0 && prog < 1.0 && f.lens.horizon > 40.f) {
                // Compute start/end rays directly in card sky pixels so the meteor is guaranteed visible
                // inside the night sky band for every lens (horizon 153..375 px).
                float dirX = (mh & 256u) ? 1.f : -1.f;
                float px0 = mix(160.f, 1120.f, hash01(mh ^ 0x33u));
                float py0 = mix(14.f, f.lens.horizon * 0.42f, hash01(mh ^ 0x44u));
                float dpx = dirX * mix(220.f, 440.f, hash01(mh ^ 0x55u));
                if (px0 + dpx > 1220.f || px0 + dpx < 60.f) dpx = -dpx;
                float dpy = mix(f.lens.horizon * 0.16f, f.lens.horizon * 0.36f, hash01(mh ^ 0x66u));
                float py1 = std::min(f.lens.horizon * 0.80f, py0 + dpy);
                auto skyRay = [&](float px, float py) {
                    return normalize(V3{(px - 640.f) / f.lens.focal, (f.lens.horizon - py) / f.lens.focal, -1.f});
                };
                f.sky.meteor = float(prog);
                f.sky.meteorStart = skyRay(px0, py0);
                f.sky.meteorEnd = skyRay(px0 + dpx, py1);
                f.sky.meteorBright = mix(1.15f, 1.85f, hash01(mh ^ 0x77u));
                f.sky.meteorTint = hash01(mh ^ 0x88u);
            }
        }
    }

    // Static set.
    Instance si; si.variation = 0;
    for (const GpuMesh* m : S.statChunks) f.add(m, si);
    for (const GpuMesh* m : S.lampChunks) {
        if (in.quality == Quality::Low && m && m->hi.z < -22.f) continue;
        f.add(m, si, false);
    }
    for (const GpuMesh* m : S.waterChunks) { Instance w; w.emissive = E.waterGlow; f.add(m, w, false); }
    for (auto& p : S.inst) {
        if (in.quality == Quality::Low && !p.shadow && p.m.m[2][3] < -22.f) continue;
        Instance i; i.world = p.m; i.tint = p.tint; i.variation = p.var; f.add(p.mesh, i, p.shadow);
    }

    // Campfires (visits + permanent canyon fires).
    const GpuMesh* pit = firePit(lib, in.plate, in.style);
    float tf = float(in.time);
    if (co.fire.z > 0) {
        float w; V3 p = fireWorld(f.lens, co.fire, w);
        if (in.plate == 26 && in.story == int(Story::Sled)) p.y = sledSlopeY(p.x, p.z);
        addFire(f, p, w, tf, in.seed, pit, mini, in.quality);
    }
    for (auto& fi : S.fires) addFire(f, fi.pos, fi.width, tf + .413f * in.plate, 77u + uint32_t(in.plate), pit, mini, in.quality);

    // Chimney smoke and waterfall spray.
    const int nChimney = in.quality == Quality::Low ? 4 : 10;
    for (size_t c = 0; c < S.chimneys.size(); c++) for (int n = 0; n < nChimney; n++) {
        float u = fract(tf * .09f + n / float(nChimney) + c * .37f);
        Particle s; s.pos = S.chimneys[c] + V3{u * 1.6f + .2f * std::sin(tf * .7f + n), u * 3.2f, -u * .4f};
        s.size = .25f + u * 1.1f; s.kind = 3; s.color = mini ? V3{.82f, .82f, .86f} : V3{.62f, .62f, .66f}; s.alpha = .28f * (1 - u) * smooth(u * 6);
        f.particles.push_back(s);
    }
    // Waterfall spray (as the photographs of the Lower Falls): a dense cloud boils out of the plunge pool and hides
    // the curtain's foot, billows roll up out of it and drift down the gorge, thinning, and a low veil hangs over
    // the pool. Each puff is drawn a little toward the lens so the big soft cards do not cut into the rock and the
    // pool behind them. Lit from above: the crowns are sunlit, the cloud's heart in the gorge's shade is greyer.
    const V3 lensEye = f.lens.pos + V3{0, f.lens.eye, 0};
    for (auto& m : S.spray) {
        const float W = m.width, Hs = m.height;
        const V3 side = normalize(cross(V3{0, 1, 0}, m.drift));
        auto puff = [&](V3 off, float size, float alpha, float lit) {
            V3 p = m.foot + side * off.x + V3{0, off.y, 0} + m.drift * off.z;
            Particle s; s.pos = p + normalize(lensEye - p) * size * .8f; s.size = size; s.kind = 4;
            s.color = (mini ? V3{.96f, .97f, 1.f} : V3{.88f, .92f, .97f}) * lit; s.alpha = alpha * m.opacity;
            f.particles.push_back(s);
        };
        Rng r(4127);
        const int nFoot = in.quality == Quality::Low ? 14 : 34;
        const int nBillow = in.quality == Quality::Low ? 10 : 26;
        const int nVeil = in.quality == Quality::Low ? 5 : 12;
        for (int n = 0; n < nFoot; n++) {   // the cloud at the foot: churning in place
            float x0 = r.range(-.55f, .55f) * W, ph = r.uni(), rate = r.range(.04f, .08f), u = fract(tf * rate + ph), sz = r.range(.8f, 1.2f);
            float y = Hs * (.06f + .22f * u * r.range(.6f, 1.f)) + .03f * W * std::sin(tf * .7f + n);
            puff({x0 * (1 + .25f * u), y, W * (r.range(-.1f, .25f) + .3f * u)}, W * (.2f + .16f * u) * sz,
                 .6f * std::pow(std::sin(PI * u), .6f), 1.05f + .55f * smoothstep(0, .4f * Hs, y));
        }
        for (int n = 0; n < nBillow; n++) {   // billows rising out of it and drifting downstream
            float x0 = r.range(-.5f, .5f) * W, ph = r.uni(), u = fract(tf * r.range(.035f, .055f) + ph), sz = r.range(.8f, 1.25f);
            float y = Hs * (.12f + .45f * std::pow(u, .8f) * r.range(.6f, 1.f));
            puff({x0 * (1 + .9f * u), y, W * (.15f + 1.3f * u)}, W * (.24f + .4f * u) * sz,
                 .42f * std::pow(1 - u, 1.4f) * smooth(u * 6), 1.25f + .55f * smoothstep(0, .5f * Hs, y));
        }
        for (int n = 0; n < nVeil; n++) {   // the low veil over the pool and the rapids below it
            float ph = r.uni(), u = fract(tf * .02f + ph);
            puff({r.range(-.8f, .8f) * W, Hs * r.range(.03f, .08f), W * (.1f + 1.6f * u)}, W * r.range(.45f, .6f),
                 .32f * std::sin(PI * u), 1.f);
        }
    }

    // Actors.
    V3 sum{}; int count = 0;
    unsigned lastBody = 0;
    int crownStarIdx = 0;
    for (auto& a : co.actors) {
        if (a.group == ActorGroup::Cast && a.model <= 8) lastBody = a.model;
        if (a.opacity <= 0.002f) continue;
        if (isParticleActor(a.group, a.model)) {
            Particle p; p.pos = a.world;
            if (a.group == ActorGroup::Village) {  // steam / smoke puff
                bool stove = a.scale < .4f;
                bool trainCoal = (in.plate == 24 && !stove);
                p.size = a.scale * (trainCoal ? .60f : .55f);
                p.kind = 3;
                p.alpha = a.opacity * (trainCoal ? .90f : (stove ? .6f : .7f));
                p.color = trainCoal ? V3{.012f, .012f, .015f} : V3{.85f, .86f, .9f};
            } else {  // snow powder burst
                p.size = a.scale * .2f; p.kind = 0; p.color = V3{1.4f, 1.45f, 1.55f}; p.alpha = .8f;
                for (int n = 0; n < 6; n++) {
                    Particle q = p; float ang = n * 1.047f + a.scale * 7; q.pos = a.world + V3{std::cos(ang), .4f + .2f * (n & 1), std::sin(ang)} * (a.scale * .14f);
                    q.size = a.scale * .09f; f.particles.push_back(q);
                }
            }
            f.particles.push_back(p); continue;
        }
        unsigned variant = meshVariant(a, in.seed);
        unsigned body = (a.group == ActorGroup::Cast && a.model >= 200) ? lastBody : 0;
        const GpuMesh* m = lib.actor(a.group, a.model, in.style, variant, body, actorLod(a, f.lens, in.quality));
        if (!m) continue;
        int off = int(f.bones.size());
        M4 root = a.root();
        for (int b = 0; b < 17; b++) f.bones.push_back(root * a.bones[size_t(b)]);
        Instance inst; inst.boneOffset = off; inst.alpha = a.opacity;
        inst.variation = float((int(a.group) * 37 + int(a.model) * 11 + int(a.member) * 5) % 97) / 97.f + .01f;
        if (in.quality == Quality::High) {
            // Dynamic actor-carried point lights for High fidelity: carried candle lanterns, sleigh/cutter brass lamps,
            // market lit planter trees, and Evergreen Express steam locomotive headlamp, firebox & parlor-car windows.
            if (a.group == ActorGroup::Cast && a.model == 10) {
                f.lights.push_back({a.point({0, -.14f, 0}, 0), 6.8f * a.scale, V3{2.35f, 1.42f, .52f} * a.opacity, .32f});
            } else if (a.group == ActorGroup::Cast && a.model == 15) {
                f.lights.push_back({a.point({0, .85f, .45f}, 0), 9.5f * a.scale, V3{2.4f, 1.62f, .66f} * a.opacity, .15f});
            } else if (a.group == ActorGroup::Cast && a.model == 21) {
                f.lights.push_back({a.world + V3{0, 1.1f * a.scale, 0}, 5.5f * a.scale, V3{1.55f, 1.02f, .45f} * a.opacity, .20f});
            } else if (a.group == ActorGroup::Village && a.model == 0) {
                f.lights.push_back({a.point({2.85f, 1.85f, 0}, 0), 16.5f * a.scale, V3{3.1f, 2.30f, 1.12f} * a.opacity, .05f});
                f.lights.push_back({a.point({-1.10f, 1.50f, 0}, 0), 5.8f * a.scale, V3{2.25f, .92f, .28f} * a.opacity, .45f});
            } else if (a.group == ActorGroup::Village && a.model == 7) {
                f.lights.push_back({a.point({0, 1.45f, 0}, 0), 8.5f * a.scale, V3{1.85f, 1.22f, .54f} * a.opacity, .08f});
            } else if (a.group == ActorGroup::Village && a.model == 10) {
                f.lights.push_back({a.point({.35f, .95f, 0}, 0), 7.8f * a.scale, V3{2.15f, 1.35f, .52f} * a.opacity, .24f});
            }
        }
        // Seated Yeti tree stars light up and slowly glow & fade with warm golden starlight (Item 4.5)!
        if (a.group == ActorGroup::Wildlife && a.model == 8) {
            static constexpr double kForestSeated[2] = {10.7, 24.8};
            int sIdx = crownStarIdx++;
            double age = -1.0;
            if (in.story == int(Story::Elves)) {
                age = in.time - kElfStarSeated;
            } else {
                double yetiT = (in.story == int(Story::Yeti)) ? in.time
                    : (in.yetiStart >= 0 ? in.time - in.yetiStart
                       : (co.guest == int(Guest::Yeti) ? in.time - arrivalStart(in.seed) : -1.0));
                if (yetiT >= 0.0) age = yetiT - kForestSeated[sIdx & 1];
            }
            if (age >= 0.0) {
                float ignite = smoothstep(0.f, 1.8f, float(age));
                float phase = float(age) * 1.02f - PI * .5f + float(sIdx) * 2.1f;
                float breath = .5f + .5f * std::sin(phase);
                float pulse = .35f + 3.85f * breath * breath;
                inst.emissive = ignite * pulse;
                f.lights.push_back({a.world + V3{0, .20f * a.scale, 0}, 2.6f + 1.4f * breath,
                                    V3{1.9f, 1.42f, .58f} * (.28f + 1.55f * breath) * ignite, .03f});
            }
        }
        f.add(m, inst, a.shadow);
        if (a.group != ActorGroup::Village || a.model >= 26) {
            if (a.world.z < -1 && a.world.z > -60) { sum += a.world; count++; }
        }
    }
    V3 focus = count ? sum / float(count) : S.actionCenter;
    // The elves' fir and its decorations (Glacier card and visiting crews).
    for (auto& et : co.elfTrees) addElfTree(f, lib, in.style, et);
    // Plate 24 Evergreen Station progressive eave & full window-perimeter elf decorations (Session 15 Item 5.1).
    if (co.depotDecor.active) addDepotDecor(f, lib, in.style, co.depotDecor);
    // The Arctic Shore whale surfaces in the open lead behind the bears.
    if (in.plate == 23) addWhale(f, lib.mesh("whale", in.style, buildWhale), t, in.seed, E.waterLevel, mini);
    // Plate 26 horse-hoof stamps between the cutter road runners; all sled & cutter runner tracks on Plates 26, 24 & 29
    // are carved dynamically behind each moving sled/cutter by SledTrackState across all quality modes!
    if (in.plate == 26 && in.story == int(Story::Cutter)) {
        const Lens L26 = f.lens;
        const GpuMesh* tm = lib.mesh("tracks26_cutter_hooves", in.style, [L26](Style) {
            MeshData m;
            const V3 snow{0.93f, 0.95f, 0.98f};
            const V3 deep = snow * V3{.46f, .52f, .64f};
            const V3 lip = snow * V3{1.05f, 1.05f, 1.04f};
            auto addStamp = [&](V3 c, float yaw, float rx, float rz, float y, V3 col) {
                V3 dx{std::cos(yaw), 0, -std::sin(yaw)}, dz{std::sin(yaw), 0, std::cos(yaw)};
                V3 cc = c; cc.y = y;
                uint32_t ctr = m.add(cc, {0, 1, 0}, {col, M_SNOW});
                const int N = 10;
                uint32_t ring = uint32_t(m.v.size());
                for (int k = 0; k < N; k++) {
                    float a = TAU * k / N;
                    V3 p = c + dx * (std::cos(a) * rx) + dz * (std::sin(a) * rz);
                    p.y = y;
                    m.add(p, {0, 1, 0}, {col, M_SNOW});
                }
                for (int k = 0; k < N; k++) m.tri(ctr, ring + uint32_t(k), ring + uint32_t((k + 1) % N));
            };
            V3 mid = L26.ground(640, 494);
            float edge = std::fabs(L26.ground(1280, 494).x - mid.x) + 3.f;
            for (float x = -edge; x <= edge; x += .375f) {
                int step = int(std::floor((x + edge) / .375f));
                float hz = mid.z + ((step & 1) ? .15f : -.15f) + .025f * std::sin(x * 1.9f);
                addStamp({x, 0, hz}, 0, .095f, .075f, .009f, lip);
                addStamp({x, 0, hz}, 0, .068f, .054f, .012f, deep);
            }
            m.computeBounds(); return m;
        });
        Instance ti; f.add(tm, ti, false);
    }
    if (sledTracks) {
        if (const GpuMesh* stm = sledTracks->update(gpu, S, in, t, co, f.snowfall)) {
            Instance sti{};
            DrawItem sdi{stm, sti, false, false};
            f.draws.push_back(sdi);
        }
    }
    if (in.plate == 21) {
        uint32_t tile = shuffleKey(in.seed ^ 0xc39d5a17u) % 12u;
        const GpuMesh* sm = lib.mesh("townSign" + std::to_string(tile), in.style, [tile](Style) {
            MeshData m; m.signFace(M4{}, 1.33f, .32f, uint8_t(tile), false); m.computeBounds(); return m;
        });
        const V3 C{-.08f, 0, -8}, u{.6f, 0, -.8f}, nrm{.8f, 0, .6f};
        V3 sp = C + u * -2.05f + nrm * .304f; sp.y = .14f;
        Instance si2; si2.world = M4::trs(sp, Q::ry(std::atan2(nrm.x, nrm.z))); f.add(sm, si2, false);
    }
    // Real-time 3D snow footsteps for High fidelity: boots, Yeti toes, polar-bear paws and cloven hooves.
    if (in.quality == Quality::High && footprints) {
        if (const GpuMesh* fm = footprints->update(gpu, S, in, t, co, f.snowfall)) {
            Instance fi{};
            DrawItem di{fm, fi, false, false};
            f.draws.push_back(di);
        }
    }
    float spread = 0; for (auto& a : co.actors) if (a.world.z < -1 && a.world.z > -60) spread = std::max(spread, dist2D(a.world, focus));
    f.shadowFocus = {focus.x, count ? 0.f : focus.y, focus.z}; f.shadowRadius = count ? clamp(spread + 5, 7, 26) : S.quietShadowRadius;
    f.shadowFarFocus = S.shadowFarFocus; f.shadowFarRadius = S.shadowFarRadius;
    // Cap active point lights per fidelity tier (12 Low, 48 Medium, 80 High), keeping those that matter most near the action.
    const size_t lightCap = in.quality == Quality::Low ? size_t(kLowLights)
                          : in.quality == Quality::High ? size_t(kMaxLights)
                                                        : size_t(kMedLights);
    if (f.lights.size() > lightCap) {
        const bool banffLow = in.quality == Quality::Low && (in.plate == 11 || in.plate == 25);
        auto score = [&](const PointLight& l) {
            float lum = std::max(l.color.x, std::max(l.color.y, l.color.z));
            float streetBoost = (banffLow && l.pos.y < 4.2f && l.pos.z > -32.f) ? 3.2f : 1.0f;
            return streetBoost * lum * std::min(l.radius, banffLow ? 10.f : 30.f) / (3 + .5f * dist2D(l.pos, focus) + 2 * std::max(0.f, l.pos.z));
        };
        std::stable_sort(f.lights.begin(), f.lights.end(), [&](const PointLight& a, const PointLight& b) { return score(a) > score(b); });
        f.lights.resize(lightCap);
    }

    // Grade per style.
    float focusDist = std::max(3.f, S.camPitch != 0 ? length(focus - (f.lens.pos + V3{0, f.lens.eye, 0})) : -focus.z);
    const float lowBanffExp = (in.quality == Quality::Low && (in.plate == 11 || in.plate == 25)) ? 1.24f : 1.0f;
    if (mini) {
        f.post.dofAmount = 7.5f; f.post.tiltShift = .6f; f.post.focusDist = focusDist; f.post.focusRange = focusDist * .45f;
        f.post.grain = .032f; f.post.saturation = 1.08f; f.post.contrast = 1.1f; f.post.vignette = .38f; f.post.weave = .35f;
        f.post.bloom = .07f * E.bloom; f.post.exposure = E.exposure * 1.02f * lowBanffExp;
        f.post.lift = {.012f, .008f, .004f}; f.post.gain = V3{1.04f, 1.0f, .93f} * E.grade;
        f.flicker = 1;
    } else {
        f.post.dofAmount = 0; f.post.grain = 0; f.post.saturation = 1.14f; f.post.contrast = 1.06f; f.post.vignette = .22f;
        f.post.bloom = .085f * E.bloom; f.post.exposure = E.exposure * lowBanffExp; f.post.lift = {.0f, .004f, .012f}; f.post.gain = V3{1.02f, 1.0f, .98f} * E.grade;
        f.flicker = 0;
    }
    f.post.saturation *= E.saturation;
}

namespace {
WipeKind wipeKindOf(Transition id) {
    switch (id) {
    case Transition::WipeClaudia:     return WipeKind::Claudia;
    case Transition::WipeHorseSleigh: return WipeKind::HorseSleigh;
    case Transition::WipeSantaSleigh: return WipeKind::SantaSleigh;
    case Transition::WipeDeer:        return WipeKind::Deer;
    case Transition::WipeBear:        return WipeKind::Bear;
    default:                          return WipeKind::Owl;
    }
}
} // namespace

bool World::prepareWipe(Transition id, Style style, uint32_t seed, const std::atomic<bool>* cancel) {
    if (!isActorWipe(id)) return true;
    WipeChoreo wc;
    choreographWipe(wipeKindOf(id), 0.5f, 1.f, seed, wc);
    struct Key { int g; unsigned m, v; bool operator<(const Key& o) const { return std::tie(g, m, v) < std::tie(o.g, o.m, o.v); } };
    std::set<Key> keys;
    for (const auto& a : wc.actors) {
        if (isParticleActor(a.group, a.model)) continue;
        unsigned v = meshVariant(a, seed);
        if (keys.insert({int(a.group), a.model, v}).second) lib.prewarmActor(a.group, a.model, style, v, 0);
    }
    for (const auto& k : keys) {
        if (cancel && cancel->load()) return false;
        lib.actor(ActorGroup(k.g), k.m, style, k.v, 0);
    }
    return true;
}

void World::composeWipe(FrameDesc& f, Transition id, float progress, float dir, uint32_t seed, Style style, float& outEdgeX, float& outSoft) {
    const bool mini = style == Style::Miniature;
    // Stop-motion Miniature steps BOTH actor pose and traversal boundary at ~12 fps (exact 38-step grid matching PS_Blend).
    float p = clamp(progress, 0.f, 1.f);
    float t = (!mini || p >= 0.9999f) ? p : std::floor(p * 38.f + 0.0001f) / 38.f;
    WipeChoreo wc;
    choreographWipe(wipeKindOf(id), t, dir, seed, wc);
    outEdgeX = wc.wipeEdgeX;
    outSoft = wc.softness;

    f = FrameDesc{};
    f.lens = wc.lens;
    f.style = style;
    f.time = double(t) * JourneyClock::fadeSeconds;
    f.stepTime = float(f.time);

    // Balanced festive key + cool winter sky fill + warm rim light so close-up faces and white fur
    // keep shading detail over both daylight (plate 1, 23) and moonlit/night (plate 6-9, 21, 22) photo backdrops.
    f.sunDir = normalize({dir >= 0 ? -.45f : .45f, .58f, .68f});
    f.sunColor = V3{1.90f, 1.70f, 1.44f};
    f.skyAmbient = V3{.30f, .38f, .54f};
    f.groundAmbient = V3{.30f, .32f, .38f};
    f.rimColor = V3{1.05f, .86f, .58f};
    f.lights.push_back({{0.f, 1.8f, -1.2f}, 12.f, {0.82f, .65f, .46f}, mini ? .35f : .05f});

    V3 focus{}; int count = 0;
    for (const auto& a : wc.actors) {
        if (a.opacity <= 0.002f || isParticleActor(a.group, a.model)) continue;
        unsigned variant = meshVariant(a, seed);
        const GpuMesh* m = lib.actor(a.group, a.model, style, variant, 0);
        if (!m) continue;
        int off = int(f.bones.size());
        M4 root = a.root();
        for (int b = 0; b < 17; b++) f.bones.push_back(root * a.bones[size_t(b)]);
        Instance inst; inst.boneOffset = off; inst.alpha = a.opacity;
        inst.variation = float((int(a.group) * 37 + int(a.model) * 11 + int(a.member) * 5) % 97) / 97.f + .01f;
        f.add(m, inst, a.shadow);
        focus += a.world; count++;
    }
    f.shadowFocus = count ? (focus / float(count)) : V3{0, 1.f, -3.8f};
    f.shadowRadius = 4.2f;

    if (mini) {
        f.post.exposure = 1.05f; f.post.saturation = 1.10f; f.post.contrast = 1.08f; f.post.grain = .028f;
        f.post.lift = {.010f, .007f, .004f}; f.post.gain = {1.03f, 1.0f, .94f}; f.flicker = 1;
    } else {
        f.post.exposure = 1.02f; f.post.saturation = 1.14f; f.post.contrast = 1.06f; f.post.grain = 0;
        f.post.lift = {0, .003f, .010f}; f.post.gain = {1.02f, 1.0f, .98f}; f.flicker = 0;
    }
}

} // namespace wp
