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

float weatherSnow(double evening, uint32_t key) {
    double position = evening / 72.; int64_t slot = int64_t(std::floor(position)); float f = ease(float(position - double(slot)));
    auto density = [&](int64_t k) { constexpr float v[] = {0, .13f, .33f, .61f, .95f, .43f}; return v[shuffleKey(uint32_t(k) + key) % 6]; };
    return mix(density(slot), density(slot + 1), f);
}

const SetData& World::set(int plate, int story, Style s) {
    int variant = setVariant(plate, story);
    std::string key = std::to_string(plate) + "/" + std::to_string(variant) + "/" + std::to_string(int(s));
    std::shared_ptr<SetSlot> slot;
    {
        std::lock_guard<std::mutex> l(setLock);
        auto& p = sets[key];
        if (!p) p = std::make_shared<SetSlot>();
        slot = p;
    }
    // Only callers of the same set wait for its build; others proceed.
    std::call_once(slot->once, [&] { slot->data = buildSet(plate, story, s, lib, gpu); });
    return *slot->data;
}

namespace {
// Level of detail of an actor's mesh (Library::actor): the coarse build once a 1.7 m figure at the actor's scale is
// under 100 picture pixels tall, where its 2.2x cells (2-3 cm on a person) are under two pixels. Bodies and the
// garments drawn over them share position and scale, so they always switch together.
unsigned actorLod(const ActorDraw& a, const Lens& lens) {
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
    const SetData& sd = set(in.plate, in.story, in.style);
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
                unsigned lod = actorLod(a, lens);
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
void addFire(FrameDesc& f, V3 p, float width, float t, uint32_t seed, const GpuMesh* pit, bool mini) {
    float k = width / .85f;
    Instance i; i.world = M4::trs(p, Q::ry(hash01(seed) * 6), {k, k, k}); i.variation = .4f; f.add(pit, i);
    float flick = .53f * std::sin(7.17f * t + .35f * std::sin(1.37f * t)) + .30f * std::sin(10.83f * t + 1.3f) + .17f * std::sin(16.7f * t);
    f.lights.push_back({p + V3{0, .45f * k, 0}, 9 * k + 4, V3{2.6f, 1.2f, .35f} * (1.f + .18f * flick), .5f});
    // Flame sheets as layered glowing particles; embers and smoke above.
    Rng r(seed);
    for (int n = 0; n < 26; n++) {
        float u = fract(t * (.9f + .4f * r.uni()) + r.uni());
        float x = r.range(-.18f, .18f) * k * (1 - u * .7f), z = r.range(-.12f, .12f) * k;
        float h = u * .55f * k * (1 + .2f * flick);
        Particle q; q.pos = p + V3{x + .05f * std::sin(t * 3 + n) * u * k, .05f * k + h, z};
        q.size = (.11f - .07f * u) * k * (mini ? 1.2f : 1.f); q.kind = 2;
        q.color = mix(V3{2.4f, 1.6f, .55f}, V3{1.8f, .35f, .05f}, u) * 1.4f; q.alpha = (1 - u) * .9f;
        f.particles.push_back(q);
    }
    for (int n = 0; n < 6; n++) {
        float u = fract(t * .37f + n / 6.f);
        Particle e; e.pos = p + V3{std::sin(n * 2.3f + t) * .2f * k, .3f * k + u * 1.4f * k, std::cos(n * 1.7f) * .15f * k};
        e.size = .012f * k + .004f; e.kind = 1; e.color = V3{3.f, 1.f, .2f}; e.alpha = (1 - u); f.particles.push_back(e);
    }
    for (int n = 0; n < 8; n++) {
        float u = fract(t * .12f + n / 8.f);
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
    const SetData& S = set(in.plate, in.story, in.style);
    ChoreoIn ci; ci.story = in.story; ci.plate = in.plate; ci.time = t; ci.seed = in.seed; ci.bearStart = in.bearStart; ci.yetiStart = in.yetiStart;
    ChoreoOut& co = lastChoreo; choreograph(ci, co);

    f.lens = co.lens; f.style = in.style; f.time = t; f.stepTime = float(t); f.fluidTime = float(in.time);
    if (S.camPitch != 0 || S.camPos.y != 0) { f.lens.pitch = S.camPitch; f.lens.pos = S.camPos; }
    const SetEnv& E = S.env;
    f.sky = E.sky; f.fog = E.fog; f.sunDir = normalize(E.sunDir); f.sunColor = E.sunColor; f.skyAmbient = E.skyAmb; f.groundAmbient = E.groundAmb;
    f.rimColor = E.rim; f.reflections = E.reflections; f.waterLevel = E.waterLevel; f.backdrop = E.backdrop;
    f.backdrop.focal = f.lens.focal; f.backdrop.horizon = f.lens.horizon;
    f.lights.clear();
    for (auto& l : S.lights) f.lights.push_back({l.pos, l.radius, l.color, l.flicker});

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
            double onset = slot * kMeteorWindow + 4.0 + hash01(mh ^ 0x11u) * 31.0;
            double dur = 1.45 + hash01(mh ^ 0x22u) * 0.65;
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
    for (const GpuMesh* m : S.lampChunks) f.add(m, si, false);
    for (const GpuMesh* m : S.waterChunks) { Instance w; w.emissive = E.waterGlow; f.add(m, w, false); }
    for (auto& p : S.inst) { Instance i; i.world = p.m; i.tint = p.tint; i.variation = p.var; f.add(p.mesh, i, p.shadow); }

    // Campfires (visits + permanent canyon fires).
    const GpuMesh* pit = firePit(lib, in.plate, in.style);
    float tf = float(in.time);
    if (co.fire.z > 0) {
        float w; V3 p = fireWorld(f.lens, co.fire, w);
        if (in.plate == 26 && in.story == int(Story::Sled)) p.y = sledSlopeY(p.x, p.z);
        addFire(f, p, w, tf, in.seed, pit, mini);
    }
    for (auto& fi : S.fires) addFire(f, fi.pos, fi.width, tf + .413f * in.plate, 77u + uint32_t(in.plate), pit, mini);

    // Chimney smoke and waterfall spray.
    for (size_t c = 0; c < S.chimneys.size(); c++) for (int n = 0; n < 10; n++) {
        float u = fract(tf * .09f + n / 10.f + c * .37f);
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
        for (int n = 0; n < 34; n++) {   // the cloud at the foot: churning in place
            float x0 = r.range(-.55f, .55f) * W, ph = r.uni(), rate = r.range(.04f, .08f), u = fract(tf * rate + ph), sz = r.range(.8f, 1.2f);
            float y = Hs * (.06f + .22f * u * r.range(.6f, 1.f)) + .03f * W * std::sin(tf * .7f + n);
            puff({x0 * (1 + .25f * u), y, W * (r.range(-.1f, .25f) + .3f * u)}, W * (.2f + .16f * u) * sz,
                 .6f * std::pow(std::sin(PI * u), .6f), 1.05f + .55f * smoothstep(0, .4f * Hs, y));
        }
        for (int n = 0; n < 26; n++) {   // billows rising out of it and drifting downstream
            float x0 = r.range(-.5f, .5f) * W, ph = r.uni(), u = fract(tf * r.range(.035f, .055f) + ph), sz = r.range(.8f, 1.25f);
            float y = Hs * (.12f + .45f * std::pow(u, .8f) * r.range(.6f, 1.f));
            puff({x0 * (1 + .9f * u), y, W * (.15f + 1.3f * u)}, W * (.24f + .4f * u) * sz,
                 .42f * std::pow(1 - u, 1.4f) * smooth(u * 6), 1.25f + .55f * smoothstep(0, .5f * Hs, y));
        }
        for (int n = 0; n < 12; n++) {   // the low veil over the pool and the rapids below it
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
                p.size = a.scale * .55f; p.kind = 3; p.alpha = a.opacity * (stove ? .6f : .7f);
                p.color = in.plate == 24 && !stove ? V3{.22f, .21f, .22f} : V3{.85f, .86f, .9f};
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
        const GpuMesh* m = lib.actor(a.group, a.model, in.style, variant, body, actorLod(a, f.lens));
        if (!m) continue;
        int off = int(f.bones.size());
        M4 root = a.root();
        for (int b = 0; b < 17; b++) f.bones.push_back(root * a.bones[size_t(b)]);
        Instance inst; inst.boneOffset = off; inst.alpha = a.opacity;
        inst.variation = float((int(a.group) * 37 + int(a.model) * 11 + int(a.member) * 5) % 97) / 97.f + .01f;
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
    // Plate 26 snow tracks (docs/spec/scenes.md §4.10): cutter runners & horse hooves along the cutter road
    // (ground(640,494)), or sled slat beds, skeg grooves, raised snow lips and flanking boot prints along both
    // toboggan lanes (upstream SledHill/hill.hpp). Low-relief non-shadowing snow ribbons sit flush on y = 0.
    if (in.plate == 26 && (in.story == int(Story::Cutter) || in.story == int(Story::Sled))) {
        const bool isCutter = in.story == int(Story::Cutter);
        const Lens L26 = f.lens;
        const GpuMesh* tm = lib.mesh(isCutter ? "tracks26_cutter" : "tracks26_sled", in.style, [isCutter, L26](Style) {
            MeshData m;
            const V3 snow{0.93f, 0.95f, 0.98f};
            const V3 packed = snow * V3{.62f, .67f, .76f};
            const V3 deep = snow * V3{.46f, .52f, .64f};
            const V3 lip = snow * V3{1.05f, 1.05f, 1.04f};
            auto groundY = [&](float x, float z) { return isCutter ? 0.f : sledSlopeY(x, z); };
            auto groundN = [&](float x, float z) { return isCutter ? V3{0, 1, 0} : sledSlopeNormal(x, z); };
            auto addRibbon = [&](V3 a, V3 b, float halfW, float y, V3 col, int segs) {
                V3 dir = normalize(b - a);
                V3 side{-dir.z, 0, dir.x};
                uint32_t base = uint32_t(m.v.size());
                for (int k = 0; k <= segs; k++) {
                    float u = k / float(segs);
                    V3 p = mix(a, b, u);
                    V3 pL = p - side * halfW, pR = p + side * halfW;
                    pL.y = groundY(pL.x, pL.z) + y; pR.y = groundY(pR.x, pR.z) + y;
                    m.add(pL, groundN(pL.x, pL.z), {col, M_SNOW});
                    m.add(pR, groundN(pR.x, pR.z), {col, M_SNOW});
                }
                for (int k = 0; k < segs; k++) {
                    uint32_t i = base + uint32_t(k * 2);
                    m.quad(i, i + 1, i + 3, i + 2);
                }
            };
            auto addStamp = [&](V3 c, float yaw, float rx, float rz, float y, V3 col) {
                V3 dx{std::cos(yaw), 0, -std::sin(yaw)}, dz{std::sin(yaw), 0, std::cos(yaw)};
                V3 cc = c; cc.y = groundY(cc.x, cc.z) + y;
                uint32_t ctr = m.add(cc, groundN(cc.x, cc.z), {col, M_SNOW});
                const int N = 10;
                uint32_t ring = uint32_t(m.v.size());
                for (int k = 0; k < N; k++) {
                    float a = TAU * k / N;
                    V3 p = c + dx * (std::cos(a) * rx) + dz * (std::sin(a) * rz);
                    p.y = groundY(p.x, p.z) + y;
                    m.add(p, groundN(p.x, p.z), {col, M_SNOW});
                }
                for (int k = 0; k < N; k++) m.tri(ctr, ring + uint32_t(k), ring + uint32_t((k + 1) % N));
            };
            if (isCutter) {
                V3 mid = L26.ground(640, 494);
                float edge = std::fabs(L26.ground(1280, 494).x - mid.x) + 3.f;
                // Twin steel cutter runners at z +/- 0.45 m: recessed groove + raised snow lips on both sides.
                for (float sd : {-1.f, 1.f}) {
                    float z = mid.z + sd * .45f;
                    addRibbon({-edge, 0, z}, {edge, 0, z}, .055f, .005f, deep, 40);
                    addRibbon({-edge, 0, z - .075f}, {edge, 0, z - .075f}, .038f, .016f, lip, 40);
                    addRibbon({-edge, 0, z + .075f}, {edge, 0, z + .075f}, .038f, .016f, lip, 40);
                }
                // Rhythmic horse hoof prints between the runners (horseStride = 1.50 m, alternating left/right).
                for (float x = -edge; x <= edge; x += .375f) {
                    int step = int(std::floor((x + edge) / .375f));
                    float hz = mid.z + ((step & 1) ? .15f : -.15f) + .025f * std::sin(x * 1.9f);
                    addStamp({x, 0, hz}, 0, .095f, .075f, .009f, lip);
                    addStamp({x, 0, hz}, 0, .068f, .054f, .012f, deep);
                }
            } else {
                // Two parallel sled hill lanes from upstream SledHill/hill.hpp: foreground (lane 0, scale .86)
                // and rear (lane 1, scale .70). Each has slat bed (.25), skeg grooves (.185) and snow lips (.285).
                struct Lane { V3 a, b; float sc; bool boots; };
                const Lane lanes[2] = {
                    {L26.ground(-165, 541), L26.ground(905, 564), .86f, true},
                    {L26.ground(-225, 392.35f), L26.ground(1500, 451), .70f, false},
                };
                for (auto& ln : lanes) {
                    V3 dir = normalize(ln.b - ln.a);
                    V3 side{-dir.z, 0, dir.x};
                    float yaw = std::atan2(dir.x, dir.z);
                    addRibbon(ln.a, ln.b, .25f * ln.sc, .004f, packed, 36);
                    for (float sd : {-1.f, 1.f}) {
                        V3 sk = side * (sd * .185f * ln.sc);
                        addRibbon(ln.a + sk, ln.b + sk, .028f * ln.sc, .008f, deep, 36);
                        V3 lp = side * (sd * .285f * ln.sc);
                        addRibbon(ln.a + lp, ln.b + lp, .042f * ln.sc, .017f, lip, 36);
                    }
                    if (ln.boots) {
                        // Flanking uphill-tow & running-start boot tracks along flank (-0.58 * scale).
                        float len = length(ln.b - ln.a);
                        int steps = int(len / .42f);
                        for (int k = 0; k <= steps; k++) {
                            V3 bp = ln.a + dir * (k * .42f) + side * ((-.58f + ((k & 1) ? .11f : -.11f)) * ln.sc);
                            addStamp(bp, yaw, .065f, .095f, .008f, lip);
                            addStamp(bp, yaw, .045f, .072f, .011f, deep);
                        }
                    }
                }
            }
            m.computeBounds(); return m;
        });
        Instance ti; f.add(tm, ti, false);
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
    float spread = 0; for (auto& a : co.actors) if (a.world.z < -1 && a.world.z > -60) spread = std::max(spread, dist2D(a.world, focus));
    f.shadowFocus = {focus.x, count ? 0.f : focus.y, focus.z}; f.shadowRadius = count ? clamp(spread + 5, 7, 26) : S.quietShadowRadius;
    f.shadowFarFocus = S.shadowFarFocus; f.shadowFarRadius = S.shadowFarRadius;
    // The renderer shades with at most kMaxLights point lights: keep the ones that matter most near the action.
    if (f.lights.size() > size_t(kMaxLights)) {
        auto score = [&](const PointLight& l) {
            float lum = std::max(l.color.x, std::max(l.color.y, l.color.z));
            return lum * std::min(l.radius, 30.f) / (3 + .5f * dist2D(l.pos, focus) + 2 * std::max(0.f, l.pos.z));
        };
        std::stable_sort(f.lights.begin(), f.lights.end(), [&](const PointLight& a, const PointLight& b) { return score(a) > score(b); });
        f.lights.resize(size_t(kMaxLights));
    }

    // Grade per style.
    float focusDist = std::max(3.f, S.camPitch != 0 ? length(focus - (f.lens.pos + V3{0, f.lens.eye, 0})) : -focus.z);
    if (mini) {
        f.post.dofAmount = 7.5f; f.post.tiltShift = .6f; f.post.focusDist = focusDist; f.post.focusRange = focusDist * .45f;
        f.post.grain = .032f; f.post.saturation = 1.08f; f.post.contrast = 1.1f; f.post.vignette = .38f; f.post.weave = .35f;
        f.post.bloom = .07f * E.bloom; f.post.exposure = E.exposure * 1.02f;
        f.post.lift = {.012f, .008f, .004f}; f.post.gain = V3{1.04f, 1.0f, .93f} * E.grade;
        f.flicker = 1;
    } else {
        f.post.dofAmount = 0; f.post.grain = 0; f.post.saturation = 1.14f; f.post.contrast = 1.06f; f.post.vignette = .22f;
        f.post.bloom = .085f * E.bloom; f.post.exposure = E.exposure; f.post.lift = {.0f, .004f, .012f}; f.post.gain = V3{1.02f, 1.0f, .98f} * E.grade;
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
