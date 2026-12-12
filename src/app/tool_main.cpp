// wp-tool: offline renders, contact sheets and motion studies (console).
#include "../render/renderer.hpp"
#include <d3d11_4.h>
#include "../core/image.hpp"
#include "../core/random.hpp"
#include "../art/characters.hpp"
#include "../motion/choreo.hpp"
#include "../world/world.hpp"
#include "../world/glacier.hpp"
#include "../art/actors.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <memory>
#include <cstdio>
#include <chrono>
#include <string>
#include <thread>
#include <atomic>

using namespace wp;

static Quality gToolQuality = Quality::Medium;
static bool gHasToolQuality = false;

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static void baseScene(FrameDesc& f, Style st) {
    f.style = st; f.time = 3.0; f.stepTime = 3.0f;
    f.lens = {190, 1020, 2.14f};
    f.sunDir = normalize({-.55f, .45f, .6f}); f.sunColor = V3{2.4f, 2.0f, 1.6f};
    f.skyAmbient = {.32f, .40f, .58f}; f.groundAmbient = {.36f, .37f, .42f};
    f.sky.zenith = {.10f, .2f, .45f}; f.sky.horizon = {.85f, .75f, .7f}; f.sky.groundHaze = {.75f, .74f, .78f};
    f.sky.sunDir = f.sunDir; f.sky.sunColor = {1.6f, 1.1f, .7f}; f.sky.sunGlow = .5f; f.sky.clouds = .3f;
    f.fog.color = {.66f, .66f, .72f}; f.fog.density = .004f;
    if (st == Style::Miniature) { f.post.dofAmount = 9; f.post.tiltShift = .7f; f.post.grain = .025f; f.post.saturation = 1.12f; f.post.contrast = 1.08f; }
    else { f.post.saturation = 1.12f; f.post.bloom = .08f; }
}

static int lineup(const std::wstring& out, Style st) {
    Gpu gpu; gpu.create(false);
    Renderer r; r.init(gpu, 1280, 600, 4);
    FrameDesc f; baseScene(f, st);
    f.lens = {300, 1600, 1.2f};
    f.post.focusDist = 6; f.post.focusRange = 2;
    f.shadowFocus = {0, 0, -6}; f.shadowRadius = 6;
    MeshData ground; ground.grid(-30, -60, 30, 2, 60, 62, [](float x, float z) { return .05f * fbm2(x * .3f, z * .3f, 3); }, [](float, float, float, V3) { return Paint{rgb(0xf4f7fb), M_SNOW}; });
    static GpuMesh gGround; gGround.upload(gpu, ground); f.add(&gGround, {});

    double t0 = now();
    std::vector<ModelMesh> models;
    Outfit a; a.coat = rgb(0x2a5d8f); a.hatKind = Hat::Bobble; models.push_back(buildHuman(Body::AdultM, a, st));
    Outfit c; c.coat = rgb(0x7a1f2b); c.hatKind = Hat::None; c.hairStyle = HairStyle::Long; c.hair = rgb(0x2a1a12); c.hairStreak = true; c.starClip = true; c.lower = Lower::Skirt; c.trousers = rgb(0x151515); c.scarf = rgb(0xf2efe6); c.scarfTail = false; c.sweater = true; c.coat = rgb(0x6e8fbf); c.mittensOn = false;
    models.push_back(buildHuman(Body::Woman, c, st));
    Outfit s; s.coat = rgb(0xb3121b); s.coatTrim = rgb(0xf6f3ee); s.hatKind = Hat::Santa; s.hat = rgb(0xb3121b); s.beard = true; s.coatLong = true; s.belt = true; s.scarfOn = false; s.mittens = rgb(0x1c1a19); s.boots = rgb(0x161312); s.trousers = rgb(0xb3121b); s.hair = rgb(0xf4f2ee);
    models.push_back(buildHuman(Body::AdultM, s, st));
    Outfit k; k.coat = rgb(0xe3a12f); k.hatKind = Hat::Beanie; k.hat = rgb(0x2f7a3c); k.scarf = rgb(0xc8202e); k.scarf2 = rgb(0xf2efe6); k.trousers = rgb(0x3b4a6b);
    models.push_back(buildHuman(Body::ChildA, k, st));
    Outfit e; e.coat = rgb(0x2f7a3c); e.hatKind = Hat::Elf; e.hat = rgb(0xc8202e); e.hatTrim = rgb(0xf2efe6); e.trousers = rgb(0xc8202e); e.belt = true; e.scarfOn = false; e.boots = rgb(0x5a3a22);
    models.push_back(buildHuman(Body::Elf, e, st));
    Outfit sk; sk.coat = rgb(0x5b3f8c); sk.skates = true; sk.whiteSkates = true; sk.hatKind = Hat::Earmuffs; sk.hat = rgb(0xf2efe6); sk.lower = Lower::Leggings; sk.hairStyle = HairStyle::Ponytail;
    models.push_back(buildHuman(Body::Woman, sk, st));
    BeastLook bear; bear.santaHat = true; models.push_back(buildBeast(Beast::Sow, bear, st));
    BeastLook cub; cub.sweater = true; models.push_back(buildBeast(Beast::Cub, cub, st));
    BeastLook deer; deer.coat = rgb(0x7a5a40); deer.antlers = true; deer.harness = true; models.push_back(buildBeast(Beast::Hind, deer, st));
    BeastLook yeti; yeti.coat = rgb(0xe9eef4); models.push_back(buildBeast(Beast::Yeti, yeti, st));
    BeastLook owl; models.push_back(buildBeast(Beast::Owl, owl, st));
    BeastLook lamb; models.push_back(buildBeast(Beast::Lamb, lamb, st));
    double t1 = now();
    size_t verts = 0; for (auto& m : models) verts += m.mesh.v.size();
    printf("built %zu models in %.2fs (%zu vertices)\n", models.size(), t1 - t0, verts);

    static std::vector<GpuMesh> gm(models.size());
    float x0 = -3.6f;
    const float xs[] = {0, .62f, 1.32f, 1.9f, 2.35f, 2.95f, 4.1f, 5.1f, 6.3f, 7.4f, 7.95f, 8.5f};
    const float sc[] = {1, 1, 1, 1, 1, 1, .62f, .5f, .7f, .67f, .79f, .82f};
    const float yw[] = {0, 0, 0, 0, 0, 0, .9f, .7f, .9f, 0, 0, .6f};
    for (size_t i = 0; i < models.size(); i++) {
        gm[i].upload(gpu, models[i].mesh);
        Pose p; p.world = {x0 + xs[i], i == 10 ? 1.2f : 0.f, -6.5f}; p.yaw = yw[i]; p.scale = sc[i];
        int off = int(f.bones.size());
        M4 root = p.rootMatrix();
        for (int b = 0; b < kBones; b++) f.bones.push_back(root * p.bones[size_t(b)].matrix());
        Instance inst; inst.boneOffset = off; inst.variation = float(i) * .13f + .1f;
        f.add(&gm[i], inst);
    }
    r.render(f, 0, 1);
    std::vector<uint8_t> px; r.readback(0, px);
    writeImage(out, r.width(), r.height(), px);
    printf("rendered in %.2fs\n", now() - t1);
    return 0;
}

static int inventory() {
    struct Key { int g; unsigned m; bool operator<(const Key& o) const { return g != o.g ? g < o.g : m < o.m; } };
    struct Info { int count = 0; float minS = 1e9f, maxS = 0; std::string where; };
    std::map<Key, Info> seen;
    const std::pair<int, int> cards[] = {{1, 23}, {2, 4}, {3, 29}, {5, 11}, {15, 13}, {16, 22}, {9, 24}, {7, 25}, {8, 28}, {10, 26}, {11, 26}, {14, 4}, {12, 4},
                                         {19, 11}, {6, 5}, {13, 14}, {17, 11}, {20, 30}, {21, 31}, {22, 20}, {4, 29}, {1, 29}, {18, 21}, {0, 2}, {0, 3}, {0, 21}, {0, 20}};
    ChoreoOut out;
    for (auto [story, plate] : cards) for (uint32_t seed : {1u, 7u, 99u, 12345u}) for (double t = 0; t < 90; t += 1.7) {
        ChoreoIn in; in.story = story; in.plate = plate; in.seed = seed; in.time = story == 16 ? t * 3.5 : t;
        if (seed == 7u) { in.bearStart = 2; in.yetiStart = 4; }
        choreograph(in, out);
        for (auto& a : out.actors) {
            auto& i = seen[{int(a.group), a.model}]; i.count++; i.minS = std::min(i.minS, a.scale); i.maxS = std::max(i.maxS, a.scale);
            std::string tag = std::to_string(story) + "/" + std::to_string(plate);
            if (i.where.find(tag) == std::string::npos && i.where.size() < 60) i.where += tag + " ";
        }
    }
    const char* gn[] = {"Wildlife", "Village", "Cast", "Workshop", "Rink", "Ladder", "Tree"};
    for (auto& [k, i] : seen) {
        auto& b = bindOf(ActorGroup(k.g), k.m);
        printf("%-9s %3u  n=%6d  scale %.2f..%.2f  headY=%.3f  soleY=%.3f  cards: %s\n", gn[k.g], k.m, i.count, i.minS, i.maxS, b[2].y, b[17].y, i.where.c_str());
    }
    return 0;
}

// Relaxed standing pose (arms lowered from the A-pose) for portraits.
static void relaxedPose(const Bind& j, Pose& p, float armDown = .95f) {
    for (int s = 0; s < 2; s++) {
        int sh = s ? RSHOULDER : LSHOULDER, el = s ? RELBOW : LELBOW, wr = s ? RWRIST : LWRIST;
        Q r = Q::rz(s ? armDown : -armDown) * Q::ry(s ? .15f : -.15f);
        V3 S = j[size_t(sh)];
        Frame f = attach(S, S, r);
        p.bones[size_t(sh)] = f; p.bones[size_t(el)] = f; p.bones[size_t(wr)] = f;
        (void)el; (void)wr;
    }
}

static int portrait(const std::wstring& out, Style st, bool head, bool face = false, bool back = false, bool hands = false) {
    Gpu gpu; gpu.create(false);
    Renderer r; r.init(gpu, 1280, 600, 4);
    FrameDesc f; baseScene(f, st);
    f.lens = face ? Lens{300, 11000, 1.6f} : hands ? Lens{300, 8200, .86f} : back ? Lens{300, 3600, 1.12f} : head ? Lens{300, 5000, 1.58f} : Lens{270, 1350, 1.05f};
    if (face) f.lens.pos = {-.36f, 0, 0};   // the front view, close
    if (hands) f.lens.pos = {-.36f, 0, 0};  // front view hands close-up
    if (back) f.lens.pos = {.36f, 0, 0};    // the back view: her sweater's back
    head = head || face || back || hands;
    f.post.focusDist = 4.2f; f.post.focusRange = 1.2f; f.post.dofAmount = st == Style::Miniature ? 4.f : 0.f; f.post.tiltShift = .2f;
    f.shadowFocus = {0, 0, -4}; f.shadowRadius = 3;
    f.sunDir = normalize({-.5f, .55f, .7f}); f.snowfall = .15f;
    f.lights.push_back({{1.2f, 1.6f, -2.8f}, 6, {1.4f, .9f, .5f}, .1f});
    MeshData ground; ground.grid(-20, -40, 20, 2, 40, 42, [](float x, float z) { return .03f * fbm2(x * .3f, z * .3f, 3); }, [](float, float, float, V3) { return Paint{rgb(0xf4f7fb), M_SNOW}; });
    static GpuMesh gGround; gGround.upload(gpu, ground); f.add(&gGround, {});
    double t0 = now();
    auto body = buildClaudia(st, 0), green = buildClaudia(st, 0, nullptr, 1); auto skirt = buildClaudia(st, 1);
    printf("Claudia: %zu vertices (%.2fs for two)\n", body.mesh.v.size(), now() - t0);
    static GpuMesh gb, gg, gs; gb.upload(gpu, body.mesh); gg.upload(gpu, green.mesh); gs.upload(gpu, skirt.mesh);
    const float yaws[] = {.0f, .65f, PI};
    for (int k = 0; k < 3; k++) {   // front (red streak), three-quarter (green streak, skirt), back
        Pose p; relaxedPose(body.bind, p); float sp = head ? .36f : .75f; p.world = {-sp + k * sp, 0, -4.4f}; p.yaw = yaws[k];
        int off = int(f.bones.size()); M4 root = p.rootMatrix();
        for (int b = 0; b < kBones; b++) f.bones.push_back(root * p.bones[size_t(b)].matrix());
        Instance inst; inst.boneOffset = off; inst.variation = .3f + k * .1f;
        f.add(k == 1 ? &gg : &gb, inst);
        if (k == 1) f.add(&gs, inst);
    }
    r.render(f, 0, 1);
    std::vector<uint8_t> px; r.readback(0, px);
    writeImage(out, r.width(), r.height(), px);
    return 0;
}

// ---------------------------------------------------------------- postcard renders
struct CardRef { int story, plate; };
static const CardRef kDeck[] = {
    {1, 23}, {2, 4}, {3, 29}, {5, 11}, {15, 13}, {16, 22}, {9, 24}, {7, 25}, {8, 28}, {10, 26}, {11, 26}, {14, 4}, {12, 4}, {19, 11}, {6, 5}, {13, 14},
    {17, 11}, {20, 30}, {21, 31}, {22, 20}, {4, 29}, {1, 29}, {18, 21}, {23, 32}, {24, 33},
    {0, 1}, {0, 2}, {0, 3}, {0, 5}, {0, 6}, {0, 7}, {0, 8}, {0, 9}, {0, 10}, {0, 14}, {0, 15}, {0, 16}, {0, 17}, {0, 18}, {0, 19}, {0, 20}, {0, 21}};

// Dev close-ups: WP_ZOOM="Z,px,py" turns the lens toward picture pixel (px, py) of the card (1280x600) and
// magnifies it Z times. The set (levels of detail included) is built for the card's own view, so this shows the
// card's geometry, only larger. Studies only; the player never reads it.
static void devZoom(Lens& l) {
    char buf[64];
    if (!GetEnvironmentVariableA("WP_ZOOM", buf, sizeof buf)) return;
    float z = 1, px = 640, py = 300;
    if (sscanf_s(buf, "%f,%f,%f", &z, &px, &py) != 3 || z <= 0) return;
    V3 d = (Q::ry(l.yaw) * Q::rx(l.pitch)).rotate(normalize(V3{(px - 640) / l.focal, (l.horizon - py) / l.focal, -1}));
    l.yaw = std::atan2(-d.x, -d.z); l.pitch = std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z));
    l.horizon = 300; l.focal *= z;
}

struct Studio {
    Gpu gpu; std::unique_ptr<Renderer> r; std::unique_ptr<Library> lib; std::unique_ptr<World> world;
    Studio(int w = 1280, int h = 600, int msaa = 4, bool forceWarp = false) {
        gpu.create(forceWarp); r = std::make_unique<Renderer>(); r->init(gpu, w, h, msaa);
        if (gHasToolQuality) r->setQuality(gToolQuality);
        lib = std::make_unique<Library>(gpu); world = std::make_unique<World>(gpu, *lib);
    }
    void shot(int story, int plate, double t, uint32_t seed, Style st, const std::wstring& out, double evening = 300, double bearStart = -1, double yetiStart = -1) {
        PostcardIn in; in.story = story; in.plate = plate; in.time = t; in.seed = seed; in.style = st;
        in.quality = gToolQuality; in.evening = evening; in.showKey = 7;
        in.bearStart = bearStart; in.yetiStart = yetiStart;
        FrameDesc f; world->compose(f, in);
        devZoom(f.lens);
        r->render(f, 0, 1);
        std::vector<uint8_t> px; r->readback(0, px);
        writeImage(out, r->width(), r->height(), px, .9f);
    }
};

static int shot(int argc, wchar_t** argv) {
    // shot <out.png> <story> <plate> <time> [seed] [style]
    if (argc < 6) { printf("usage: wp-tool shot out.png story plate time [seed] [style]\n"); return 1; }
    Studio s;
    double t0 = now();
    s.shot(_wtoi(argv[3]), _wtoi(argv[4]), _wtof(argv[5]), argc > 6 ? uint32_t(_wtoi(argv[6])) : 1u, argc > 7 && _wtoi(argv[7]) ? Style::Miniature : Style::Storybook, argv[2]);
    printf("shot in %.2fs\n", now() - t0);
    return 0;
}

static int shots(int argc, wchar_t** argv) {
    // shots <outPrefix> <story> <plate> <seed> <style> <t1> [t2 ...]: one studio, many moments. A "bears" or "yeti"
    // token among the times calls that guest at time 0 for the shots after it.
    std::wstring prefix = argv[2]; int story = _wtoi(argv[3]), plate = _wtoi(argv[4]); uint32_t seed = uint32_t(wcstoul(argv[5], nullptr, 10));
    Style st = _wtoi(argv[6]) ? Style::Miniature : Style::Storybook;
    Studio s; int n = 0; double bears = -1, yeti = -1;
    for (int i = 7; i < argc; i++) {
        std::wstring a = argv[i];
        if (a == L"bears") { bears = 0; continue; }
        if (a == L"yeti") { yeti = 0; continue; }
        double t = _wtof(argv[i]);
        wchar_t name[64]; swprintf(name, 64, L"_%02d_t%.1f.jpg", n++, t);
        s.shot(story, plate, t, seed, st, prefix + name, 300, bears, yeti);
    }
    printf("%d shots\n", n);
    return 0;
}

static int sheet(int argc, wchar_t** argv) {
    // sheet <dir> <style> [time] : renders all 41 postcards
    std::wstring dir = argv[2]; Style st = argc > 3 && _wtoi(argv[3]) ? Style::Miniature : Style::Storybook;
    double t = argc > 4 ? _wtof(argv[4]) : 14.0;
    CreateDirectoryW(dir.c_str(), nullptr);
    Studio s; int n = 0;
    for (auto c : kDeck) {
        double t0 = now();
        wchar_t name[256]; swprintf(name, 256, L"%s\\%02d_s%02d_p%02d.jpg", dir.c_str(), n++, c.story, c.plate);
        double tt = c.story == 16 ? 200.0 : t;
        s.shot(c.story, c.plate, tt, 11u + uint32_t(n) * 7u, st, name);
        printf("%2d story %2d plate %2d  %.2fs\n", n, c.story, c.plate, now() - t0); fflush(stdout);
    }
    return 0;
}

// Percentile of a sample (p in 0..100); same convention as the original median/p95 (index n * p / 100).
static double pct(std::vector<double> v, double p) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(double(v.size()) * p / 100.0))];
}
static double mean(const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? 0 : s / double(v.size()); }
static FILE* openCsv(const wchar_t* path) { FILE* f = nullptr; return _wfopen_s(&f, path, L"w") == 0 ? f : nullptr; }

// Waits for the GPU to finish everything submitted so far. A D3D11.3 fence lets the CPU sleep on an event: on
// laptops the CPU and the integrated GPU share one power budget, and spinning on a query costs the GPU clock speed
// (run-to-run swings of 50 % were measured with the spin). Falls back to an event query.
struct GpuWait {
    Gpu& g; ComPtr<ID3D11Fence> fence; ComPtr<ID3D11DeviceContext4> ctx4; HANDLE ev = nullptr; UINT64 value = 0; ComPtr<ID3D11Query> q;
    explicit GpuWait(Gpu& gpu) : g(gpu) {
        ComPtr<ID3D11Device5> d5;
        if (SUCCEEDED(gpu.dev.As(&d5)) && SUCCEEDED(gpu.ctx.As(&ctx4)) && SUCCEEDED(d5->CreateFence(0, D3D11_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence))))
            ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!ev) { fence.Reset(); D3D11_QUERY_DESC qd{D3D11_QUERY_EVENT, 0}; check(gpu.dev->CreateQuery(&qd, &q), "query"); }
    }
    ~GpuWait() { if (ev) CloseHandle(ev); }
    GpuWait(const GpuWait&) = delete; GpuWait& operator=(const GpuWait&) = delete;
    void operator()() {
        if (fence) { ctx4->Signal(fence.Get(), ++value); check(fence->SetEventOnCompletion(value, ev), "fence event"); ctx4->Flush(); WaitForSingleObject(ev, INFINITE); return; }
        g.ctx->End(q.Get()); BOOL done = FALSE; while (g.ctx->GetData(q.Get(), &done, sizeof done, 0) != S_OK) Sleep(0);
    }
};

static int bench(int argc, wchar_t** argv) {
    // bench <story> <plate> [style] [w] [h] [msaa] [frames] [start time, s] [per-frame csv]
    int story = _wtoi(argv[2]), plate = _wtoi(argv[3]);
    Style st = argc > 4 && _wtoi(argv[4]) ? Style::Miniature : Style::Storybook;
    int w = argc > 5 ? _wtoi(argv[5]) : 1920, h = argc > 6 ? _wtoi(argv[6]) : 900, msaa = argc > 7 ? _wtoi(argv[7]) : 4, frames = argc > 8 ? _wtoi(argv[8]) : 120;
    double start = argc > 9 ? _wtof(argv[9]) : 10.0;
    FILE* csv = argc > 10 ? openCsv(argv[10]) : nullptr;
    Studio s(w, h, msaa);
    printf("GPU: %s (%ls), %dx%d, MSAA %d, %s, %s\n", s.gpu.warp ? "WARP" : "hardware",
           s.gpu.adapterName.empty() ? L"default" : s.gpu.adapterName.c_str(),
           w, h, s.r->sampleCount(), styleName(st), qualityName(s.r->currentQuality()));
    PostcardIn in; in.story = story; in.plate = plate; in.seed = 12345; in.style = st; in.quality = gToolQuality; in.evening = 300; in.showKey = 7;
    double t0 = now(); s.world->prepare(in, start - 10, start + 50); printf("prepare(%.0f..%.0f s): %.2f s\n", start - 10, start + 50, now() - t0);
    ChoreoIn ci; ci.story = story; ci.plate = plate; ci.seed = 12345; ChoreoOut co;
    t0 = now(); for (int i = 0; i < 400; i++) { ci.time = i * .15; choreograph(ci, co); }
    printf("choreograph: %.3f ms/call (%zu actors)\n", (now() - t0) / 400 * 1e3, co.actors.size());
    GpuWait sync(s.gpu);
    std::vector<double> cpu, total;
    std::map<std::string, double> passes; size_t tris = 0, draws = 0, meshes = 0;
    double sub[Renderer::SP_Count][3] = {};
    double lightTris = 0; size_t lightCount = 0; std::vector<std::pair<double, float>> biggest;
    s.r->profiling = true;
    for (int i = 0; i < frames + 5; i++) {
        in.time = start + i / 60.0; in.frameIndex = uint32_t(i);
        double a = now(); FrameDesc f; s.world->compose(f, in); double b = now();
        s.r->render(f, 0, uint32_t(i)); sync(); double c = now();
        s.r->readTimings();
        if (i >= 5) {
            cpu.push_back((b - a) * 1e3); total.push_back((c - a) * 1e3);
            for (auto& [n, ms] : s.r->timings) passes[n] += ms / frames;
            for (int p = 0; p < Renderer::SP_Count; p++) {
                sub[p][0] += double(s.r->passStats[p].draws) / frames; sub[p][1] += double(s.r->passStats[p].tris) / frames;
                sub[p][2] += double(s.r->passStats[p].lampTris) / frames;
            }
            lightTris += s.r->passStats[Renderer::SP_MainColor].lightTris;
            lightCount = std::min<size_t>(f.lights.size(), size_t(kMaxLights));
            if (csv) {
                if (i == 5) { fprintf(csv, "frame,time,compose_ms,total_ms"); for (auto& [n, ms] : s.r->timings) fprintf(csv, ",%s", n); fprintf(csv, "\n"); }
                fprintf(csv, "%d,%.4f,%.3f,%.3f", i - 5, in.time, cpu.back(), total.back());
                for (auto& [n, ms] : s.r->timings) fprintf(csv, ",%.3f", ms);
                fprintf(csv, "\n");
            }
        }
        if (i == 0) {
            std::set<const GpuMesh*> u; draws = f.draws.size();
            std::map<const GpuMesh*, std::pair<double, int>> perMesh; std::set<const GpuMesh*> skinned;
            for (auto& d : f.draws) {
                tris += d.mesh->count / 3; u.insert(d.mesh); perMesh[d.mesh].first += d.mesh->count / 3; perMesh[d.mesh].second++;
                if (d.inst.boneOffset >= 0) skinned.insert(d.mesh);
            }
            meshes = u.size();
            for (auto& [m, t] : perMesh) biggest.push_back({t.first, float(t.second) + (skinned.count(m) ? .5f : 0.f)});
        }
    }
    if (csv) fclose(csv);
    printf("draw items %zu, unique meshes %zu, triangles %.2f M (main-view input, frame 0)\n", draws, meshes, tris / 1e6);
    printf("submitted per pass (frame mean): draws, triangles, emissive-bulb share\n");
    for (int p = 0; p < Renderer::SP_Count; p++)
        printf("  %-12s %5.0f draws %7.3f M tris  bulbs %4.1f %%\n", Renderer::statName(p), sub[p][0], sub[p][1] / 1e6, sub[p][1] > 0 ? 100 * sub[p][2] / sub[p][1] : 0.);
    printf("point lights per shaded triangle (main colour, triangle-weighted): %.1f of %zu\n", lightTris / std::max(sub[Renderer::SP_MainColor][1] * frames, 1.), lightCount);
    std::sort(biggest.begin(), biggest.end(), [](auto& a, auto& b) { return a.first > b.first; });
    printf("largest meshes (frame 0; triangles over all instances, instances, s = skinned):");
    for (size_t q = 0; q < std::min<size_t>(biggest.size(), 8); q++)
        printf("  %.0fk x%d%s", biggest[q].first / 1e3, int(biggest[q].second), biggest[q].second - std::floor(biggest[q].second) > .25f ? "s" : "");
    printf("\n");
    for (auto& [n, ms] : passes) printf("  %-15s %6.2f ms\n", n.c_str(), ms);
    double avgCpu = mean(cpu), avg = mean(total);
    printf("compose %.2f ms; frame (compose+render+GPU) avg %.2f ms, median %.2f, p95 %.2f, p99 %.2f  => %.1f fps single, %.1f fps during fades\n",
           avgCpu, avg, pct(total, 50), pct(total, 95), pct(total, 99), 1000 / avg, 1000 / (2 * avg));
    return 0;
}

// montage <out.jpg> <cols> <thumbW> [--crop x y w h] <dir|files...>: labelled contact sheet (GDI halftone scaling);
// --crop takes the same rectangle (source pixels) from every image.
static int montage(int argc, wchar_t** argv) {
    std::wstring out = argv[2]; int cols = std::max(1, _wtoi(argv[3])), tw = std::max(64, _wtoi(argv[4]));
    int first = 5, cx = 0, cy = 0, cw = 0, ch = 0;
    if (argc >= 10 && std::wstring(argv[5]) == L"--crop") { cx = _wtoi(argv[6]); cy = _wtoi(argv[7]); cw = _wtoi(argv[8]); ch = _wtoi(argv[9]); first = 10; }
    std::vector<std::wstring> files;
    for (int i = first; i < argc; i++) {
        std::wstring a = argv[i];
        DWORD attr = GetFileAttributesW(a.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((a + L"\\*").c_str(), &fd);
            std::vector<std::wstring> names;
            if (h != INVALID_HANDLE_VALUE) {
                do { std::wstring n = fd.cFileName; if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (n.find(L".jpg") != std::wstring::npos || n.find(L".png") != std::wstring::npos)) names.push_back(a + L"\\" + n); } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
            std::sort(names.begin(), names.end()); files.insert(files.end(), names.begin(), names.end());
        } else files.push_back(a);
    }
    if (files.empty()) { printf("no images\n"); return 1; }
    int th = cw > 0 ? tw * ch / cw : tw * 600 / 1280, rows = int((files.size() + size_t(cols) - 1) / size_t(cols)), W = cols * tw, H = rows * th;
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr; HDC dc = CreateCompatibleDC(nullptr); HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, bmp); SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr);
    HFONT font = CreateFontW(-std::max(11, tw / 28), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    SelectObject(dc, font); SetBkMode(dc, OPAQUE); SetBkColor(dc, RGB(0, 0, 0)); SetTextColor(dc, RGB(255, 240, 200));
    for (size_t i = 0; i < files.size(); i++) {
        int w, h; std::vector<uint8_t> px;
        if (!readImage(files[i], w, h, px)) continue;
        if (cw > 0) {  // keep only the crop rectangle (clamped to the image)
            int x0 = std::clamp(cx, 0, w - 1), y0 = std::clamp(cy, 0, h - 1), ww = std::min(cw, w - x0), hh = std::min(ch, h - y0);
            std::vector<uint8_t> sub(size_t(ww) * hh * 4);
            for (int y = 0; y < hh; y++) memcpy(&sub[size_t(y) * ww * 4], &px[(size_t(y0 + y) * w + x0) * 4], size_t(ww) * 4);
            px.swap(sub); w = ww; h = hh;
        }
        for (size_t p = 0; p < px.size(); p += 4) std::swap(px[p], px[p + 2]);  // RGBA -> BGRA
        BITMAPINFO sb = bi; sb.bmiHeader.biWidth = w; sb.bmiHeader.biHeight = -h;
        int x = int(i % size_t(cols)) * tw, y = int(i / size_t(cols)) * th;
        StretchDIBits(dc, x, y, tw, th, 0, 0, w, h, px.data(), &sb, DIB_RGB_COLORS, SRCCOPY);
        std::wstring name = files[i].substr(files[i].find_last_of(L"\\/") + 1);
        TextOutW(dc, x + 3, y + 2, name.c_str(), int(name.size()));
    }
    GdiFlush();
    std::vector<uint8_t> rgba(size_t(W) * H * 4); const uint8_t* s = (const uint8_t*)bits;
    for (size_t p = 0; p < rgba.size(); p += 4) { rgba[p] = s[p + 2]; rgba[p + 1] = s[p + 1]; rgba[p + 2] = s[p]; rgba[p + 3] = 255; }
    SelectObject(dc, old); DeleteObject(font); DeleteObject(bmp); DeleteDC(dc);
    writeImage(out, W, H, rgba, .88f);
    printf("%zu images -> %ls (%dx%d)\n", files.size(), out.c_str(), W, H);
    return 0;
}

// The real outline of a set spruce (template spruce(1000 + v, 10 m), Storybook): for each 10 cm slice of height and
// each 10-degree sector, the largest radius its needles (boughs and their snow) and its bark reach.
struct SpruceShell {
    static constexpr int ny = 110, na = 36; static constexpr float dy = .1f;
    std::vector<float> needles, bark;  // [slice * na + sector], template metres; 0 = nothing there
    explicit SpruceShell(int v) : needles(size_t(ny) * na, 0), bark(size_t(ny) * na, 0) {
        MeshData m = spruce(Style::Storybook, 1000u + uint32_t(v), 10.f, .75f);
        auto at = [&](uint32_t i) { const auto& p = m.v[i].p; return V3{p[0], p[1], p[2]}; };
        for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
            uint8_t mat = m.v[m.i[t]].c[3];
            if (mat != M_BARK && mat != M_NEEDLES && mat != M_SNOW) continue;
            auto& dst = mat == M_BARK ? bark : needles;
            V3 A = at(m.i[t]), B = at(m.i[t + 1]), C = at(m.i[t + 2]);
            const int n = 16;  // ~4 cm between samples on the largest bough triangles, finer than a slice
            for (int a = 0; a <= n; a++) for (int b = 0; a + b <= n; b++) {
                float u = a / float(n), w = b / float(n);
                V3 p = A * u + B * w + C * (1 - u - w);
                int j = int(p.y / dy); if (j < 0 || j >= ny) continue;
                float& r = dst[size_t(j) * na + sector(std::atan2(p.z, p.x))];
                r = std::max(r, std::sqrt(p.x * p.x + p.z * p.z));
            }
        }
    }
    static size_t sector(float a) { return size_t(int(std::floor(a / TAU * na)) % na + na) % na; }
    // How far (template metres) the point at radius r, angle a, height y is inside the shell; very negative = clear.
    float depth(const std::vector<float>& s, float r, float a, float y) const {
        int j = int(std::floor(y / dy)); if (j < 0 || j >= ny) return -1e9f;
        float R = s[size_t(j) * na + sector(a)];
        return R > 0 ? R - r : -1e9f;
    }
};

// The motion study's bodies: people and walking animals (the actor builders' person rule), not props, vehicles or
// garments.
static bool isBody(ActorGroup g, unsigned m) {
    switch (g) {
    case ActorGroup::Cast: return m <= 8 || m == 13 || m == 31 || (m >= 22 && m <= 24) || (m >= 36 && m <= 38);  // 13: lamb, 31: donkey, 36-38: skiers
    case ActorGroup::Village: return (m >= 26 && m <= 29) || m == 34 || m == 35;
    case ActorGroup::Wildlife: return m <= 4;  // bears, deer, the Yeti (not the owl, the flying team or the star)
    case ActorGroup::Workshop: return m <= 1 || m == 3;
    case ActorGroup::Rink: return true;
    default: return false;
    }
}

static int study(int argc, wchar_t** argv) {
    // study <out.md> [spacing|obstacles]: measured motion/set checks for every postcard of the deck. Ground contact
    // always runs; a section name runs only that section besides (for quick work).
    std::wstring out = argv[2];
    const std::wstring only = argc >= 4 ? argv[3] : L"";
    const bool doSpacing = only.empty() || only == L"spacing", doObstacles = only.empty() || only == L"obstacles";
    gSetStudy = true;  // sets built from here on also record where their pieces stand (Set obstacles)
    Studio s(320, 150, 1);
    FILE* f = nullptr; if (_wfopen_s(&f, out.c_str(), L"w") || !f) { printf("cannot write %ls\n", out.c_str()); return 1; }
    fprintf(f, "# Motion study (r1)\n\nWritten by `wp-tool study`. Every number below is measured by the program.\n\n");
    fprintf(f, "## Ground contact\n\nThe choreography stands every person and animal on y = 0. For each postcard the program samples the\n"
               "choreography (12 seeds over 200 s, with visiting guests and the bear / Yeti calls where the plate takes them),\n"
               "marks the 0.5 m cells under ground-level actors and reports the worst terrain height on those cells before and\n"
               "after the set flattens them (`Kit::flat`). Beds deeper than 10 cm (under ice, in rivers) are excluded.\n"
               "`-` means the set's ground there is level by construction (no height field to flatten) or nobody walks.\n\n");
    fprintf(f, "| Card | Story | Plate | Trodden cells | Worst before | Worst after | Build |\n|---|---|---|---|---|---|---|\n");
    int n = 0; float worst = 0;
    for (auto c : kDeck) {
        double t0 = now();
        const SetData& d = s.world->set(c.plate, c.story, Style::Storybook);
        if (d.treadRawMax >= 0) {
            fprintf(f, "| %d | %d | %d | %d | %.1f cm | %.1f cm | %.1f s |\n", n, c.story, c.plate, d.treadCells, d.treadRawMax * 100, d.treadFlatMax * 100, now() - t0);
            worst = std::max(worst, d.treadFlatMax);
        } else fprintf(f, "| %d | %d | %d | - | - | - | %.1f s |\n", n, c.story, c.plate, now() - t0);
        printf("%2d story %2d plate %2d  %.1fs\n", n, c.story, c.plate, now() - t0); fflush(stdout);
        n++;
    }
    fprintf(f, "\nWorst remaining height under a walker: **%.1f cm**.\n", worst * 100);

    if (doSpacing) {
    // Spacing and planted feet: 60 s at 30 Hz (seed 11) per story/plate pair.
    fprintf(f, "\n## Spacing and planted feet\n\nEach story/plate pair is sampled for 60 s at 30 Hz (seed 11, background life on).\n"
               "*Clearance* is the closest approach between two ground-level bodies' footprints (people r = 0.22 m x scale,\n"
               "animals r = 0.45 m x scale; negative = footprints overlap; props, vehicles and garments are not bodies, and\n"
               "pairs that are both beyond the picture's edges are skipped); where negative the time and the two actors are\n"
               "given. *Slip* is how far a person's sole moves between\n"
               "frames while it stays planted (sole < 6 mm in both frames; moves over 0.3 m are re-entries and are skipped;\n"
               "where the worst is over 2 cm its time and actor are given);\n"
               "skating cards glide by design and are not measured. *Carried* counts the planted-sole samples left out because\n"
               "the body moved as one: both soles moved with the root (within 3 mm of its own move of over 3 mm) or together\n"
               "(the same move, over 3 mm), as a rider on a sled, cutter or train does.\n"
               "*Lowest sole* is the lowest any person's sole goes (below 0 = into the floor; parts parked more than 1 m below\n"
               "the floor to hide them are ignored; where it is below -2 cm the time and actor (group x 1000 + model) are given).\n"
               "Overlays sharing their owner's pose are not counted as neighbours.\n\n"
               "| Story | Plate | Actors | Clearance | Feet | Carried | Slip p99 | Slip max | Lowest sole |\n|---|---|---|---|---|---|---|---|---|\n");
    std::set<int> seen;
    for (auto c : kDeck) {
        if (!seen.insert(c.story * 100 + c.plate).second) continue;
        bool skating = c.story == 15 || c.story == 20 || c.story == 22;
        struct Soles { V3 L, R, root; };
        ChoreoOut co; std::map<uint64_t, Soles> prev; std::vector<float> slips; size_t carried = 0; float slipMax = 0, slipAt = 0; int slipWho = 0;
        float clear = 1e9f, clearAt = 0, low = 1e9f, lowAt = 0; int lowWho = 0, clearA = 0, clearB = 0; size_t most = 0;
        for (int fr = 0; fr < 1800; fr++) {
            ChoreoIn ci; ci.story = c.story; ci.plate = c.plate; ci.time = fr / 30.0; ci.seed = 11; choreograph(ci, co);
            struct Foot { V3 p; float r; int who; bool seen; }; std::vector<Foot> ground;
            std::map<uint64_t, Soles> now_;
            for (auto& a : co.actors) {
                if (a.opacity <= .01f || std::fabs(a.world.y) > .4f || !isBody(a.group, a.model)) continue;
                bool animal = a.group == ActorGroup::Wildlife || (a.group == ActorGroup::Cast && a.model == 13);
                float r = (animal ? .45f : .22f) * a.scale, depth = std::max(-a.world.z, .1f), px = co.lens.project(a.world).x, rp = r * co.lens.focal / depth;
                ground.push_back({a.world, r, int(a.group) * 1000 + int(a.model), px > -rp && px < 1280 + rp});
                if (animal) continue;
                const auto& b = bindOf(a.group, a.model);
                if (std::fabs(b[17].y) > .05f || std::fabs(b[18].y) > .05f) continue;  // not a human rig
                V3 L = a.point(b[17], 5), R = a.point(b[18], 11);
                if (std::min(L.y, R.y) > -1 && std::min(L.y, R.y) < low) { low = std::min(L.y, R.y); lowAt = float(ci.time); lowWho = int(a.group) * 1000 + int(a.model); }
                uint64_t key = (uint64_t(a.group) << 40) | (uint64_t(a.model) << 20) | a.member;
                now_[key] = {L, R, a.world};
                auto it = prev.find(key);
                if (!skating && it != prev.end()) {
                    const Soles& o = it->second; V3 d = a.world - o.root, dL = L - o.L, dR = R - o.R;
                    auto flat = [](V3 v) { return std::sqrt(v.x * v.x + v.z * v.z); };
                    // Carried: both soles move with the root, or (riders posed through their bones) with each other.
                    bool carry = (flat(d) > .003f && flat(dL - d) < .003f && flat(dR - d) < .003f) || (flat(dL) > .003f && flat(dL - dR) < .003f);
                    auto planted = [&](V3 p, V3 q) {
                        float m = dist2D(p, q); if (!(p.y < .006f && q.y < .006f && m < .3f)) return;
                        if (carry) { carried++; return; }
                        slips.push_back(m);
                        if (m > slipMax) { slipMax = m; slipAt = float(ci.time); slipWho = int(a.group) * 1000 + int(a.model); }
                    };
                    planted(L, o.L); planted(R, o.R);
                }
            }
            prev.swap(now_); most = std::max(most, ground.size());
            for (size_t i = 0; i < ground.size(); i++) for (size_t j = i + 1; j < ground.size(); j++) {
                if (!ground[i].seen && !ground[j].seen) continue;  // both beyond the picture's edges
                float dd = dist2D(ground[i].p, ground[j].p);
                if (dd < .02f) continue;  // overlays share their owner's pose
                float cl2 = dd - ground[i].r - ground[j].r;
                if (cl2 < clear) { clear = cl2; clearAt = float(ci.time); clearA = ground[i].who; clearB = ground[j].who; }
            }
        }
        std::sort(slips.begin(), slips.end());
        char cl[64], s99[32], smax[48], lo[64];
        if (most > 1) snprintf(cl, 64, clear < 0 ? "%.2f m (t %.1f, %d / %d)" : "%.2f m", clear, clearAt, clearA, clearB); else snprintf(cl, 64, "-");
        if (!slips.empty()) { snprintf(s99, 32, "%.1f mm", slips[slips.size() * 99 / 100] * 1000); snprintf(smax, 48, slipMax > .02f ? "%.1f mm (t %.1f, %d)" : "%.1f mm", slipMax * 1000, slipAt, slipWho); }
        else { snprintf(s99, 32, skating ? "glide" : "-"); snprintf(smax, 32, skating ? "glide" : "-"); }
        if (low < 1e8f) snprintf(lo, 64, low < -.02f ? "%.1f cm (t %.1f, %d)" : "%.1f cm", low * 100, lowAt, lowWho); else snprintf(lo, 64, "-");
        fprintf(f, "| %d | %d | %zu | %s | %zu | %zu | %s | %s | %s |\n", c.story, c.plate, most, cl, slips.size(), carried, s99, smax, lo);
        printf("motion story %2d plate %2d done\n", c.story, c.plate); fflush(stdout);
    }
    }  // spacing

    if (only.empty()) {
    // Glacier decorations: each piece swaps from the copy in an elf's hands to the hung copy at one instant.
    fprintf(f, "\n## Glacier decorations\n\nEvery glass ball, lamp strand and garland the elves hang is drawn from the elf's hand until a set\n"
               "instant, then from its place on the fir. *Jump* is how far the piece's line (start, middle, end) moves at\n"
               "that swap, sampled 1/60 s before it (Glacier card, seed 1). *Lamps lit* counts the lamps hanging on the fir.\n\n"
               "| Piece | Count | Swaps seen | Worst jump |\n|---|---|---|---|\n");
    {
        const char* kinds[] = {"Glass ball", "Lamp strand", "Garland"};
        float jump[3] = {}; int count[3] = {}, seenSwap[3] = {};
        ChoreoOut co;
        for (auto& p : elfPieces()) {
            int k = int(p.kind); count[k]++;
            ChoreoIn ci; ci.story = 16; ci.plate = 22; ci.seed = 1; ci.time = p.commit - 1 / 60.0; choreograph(ci, co);
            const ElfPiece* m = nullptr;
            for (auto& tree : co.elfTrees) for (auto& q : tree.moving) if (q.kind == p.kind && q.index == p.index) m = &q;
            if (!m) continue;
            seenSwap[k]++;
            for (float u : {0.f, .5f, 1.f}) jump[k] = std::max(jump[k], length(m->frame.point({u * p.length, 0, 0}) - p.frame.point({u * p.length, 0, 0})));
        }
        for (int k = 0; k < 3; k++) fprintf(f, "| %s | %d | %d | %.1f mm |\n", kinds[k], count[k], seenSwap[k], jump[k] * 1000);
        fprintf(f, "\n| Show clock | 30 | 60 | 100 | 150 | 200 | 260 | 318.97 |\n|---|---|---|---|---|---|---|---|\n| Lamps lit |");
        for (float c : {30.f, 60.f, 100.f, 150.f, 200.f, 260.f, 318.97f}) fprintf(f, " %d |", elfLampsLit(c));
        fprintf(f, "\n");
    }

    // Skates: the steel of each skater's mesh, skinned by the frame's bones, against the ice (y = 0).
    fprintf(f, "\n## Skate blades on the ice\n\nEach skating card is sampled for 60 s at 30 Hz (seed 11). For every skater on the ice (not in the\n"
               "air), the program skins the steel blade vertices of its actual mesh with that frame's bones and takes the\n"
               "bottom of the lower blade: 0 = touching the ice, negative = cutting into it. Upstream checks require\n"
               "-7...+4 mm. *Separation* is the closest approach of two skaters' centres (upstream minimum over 32 seeds:\n"
               "Ribbon 2.31 m, pond 1.85 m, Superior 5.10 m).\n\n"
               "| Card | Style | Samples | Lowest | p1 | Median | p99 | Highest | Separation |\n|---|---|---|---|---|---|---|---|---|\n");
    {
        struct SkateCard { int story, plate; const char* name; };
        const SkateCard cards[] = {{15, 13, "Ribbon Rink"}, {20, 30, "Lantern pond"}, {22, 20, "Superior shore"}};
        for (auto& sc : cards) for (int style = 0; style < 2; style++) {
            std::map<uint64_t, MeshData> steel;  // blade vertices per actor mesh
            std::vector<float> lows; float sep = 1e9f; ChoreoOut co;
            for (int fr = 0; fr < 1800; fr++) {
                ChoreoIn ci; ci.story = sc.story; ci.plate = sc.plate; ci.time = fr / 30.0; ci.seed = 11; choreograph(ci, co);
                unsigned lastBody = 0; std::vector<V3> skaters;
                for (auto& a : co.actors) {
                    if (a.group == ActorGroup::Cast && a.model <= 8) lastBody = a.model;
                    bool runner = a.group == ActorGroup::Cast && (a.model == 19 || a.model == 20);
                    if ((a.group != ActorGroup::Rink && !runner) || a.opacity < .01f) continue;
                    skaters.push_back(a.world);
                    if (a.air > 0) continue;
                    unsigned body = runner ? lastBody : 0;
                    uint64_t key = (uint64_t(a.group) << 32) | (uint64_t(a.model) << 16) | body;
                    auto it = steel.find(key);
                    if (it == steel.end()) {
                        MeshData m = buildActorMesh(a.group, a.model, Style(style), 0, body), s2;
                        for (auto& v : m.v) if (v.c[3] == M_STEEL) s2.v.push_back(v);
                        it = steel.emplace(key, std::move(s2)).first;
                    }
                    float lowest = 1e9f; M4 root = a.root();
                    for (auto& v : it->second.v) lowest = std::min(lowest, root.point(a.bones[size_t(v.b[0])].point({v.p[0], v.p[1], v.p[2]})).y);
                    if (lowest < 1e8f) lows.push_back(lowest);
                }
                for (size_t i = 0; i < skaters.size(); i++) for (size_t j = i + 1; j < skaters.size(); j++) {
                    float dd = dist2D(skaters[i], skaters[j]);
                    if (dd > .02f) sep = std::min(sep, dd);
                }
            }
            std::sort(lows.begin(), lows.end());
            auto mm = [&](size_t i) { return lows.empty() ? 0.f : lows[std::min(i, lows.size() - 1)] * 1000; };
            fprintf(f, "| %s | %s | %zu | %.1f mm | %.1f mm | %.1f mm | %.1f mm | %.1f mm | %.2f m |\n", sc.name, style ? "Miniature" : "Storybook", lows.size(),
                    mm(0), mm(lows.size() / 100), mm(lows.size() / 2), mm(lows.size() * 99 / 100), mm(lows.size() - 1), sep);
            printf("skates %s style %d done\n", sc.name, style); fflush(stdout);
        }
    }

    }  // glacier, skates

    if (doObstacles) {
    // Set obstacles: how far an actor reaches into a spruce (its real trunk and needles) or a building / prop.
    fprintf(f, "\n## Set obstacles\n\nEach postcard is sampled over 200 s at 2 Hz for 4 seeds (with the bear / Yeti calls where the plate takes\n"
               "them). *Trunk* and *Boughs* test every vertex of each nearby actor's own mesh (Storybook, skinned with that\n"
               "frame's bones) against the spruce's real outline: the largest radius its bark and its needles reach in each\n"
               "10 cm slice of height and 10-degree sector. *Solid* tests the actor's footprint (people r = 0.22 m x scale,\n"
               "animals 0.45 m x scale) against every other placed piece where its triangles reach into the 0.15-1.5 m band\n"
               "(walls, boards, fences, props; 10 cm cells). *Depth* is the deepest an actor reaches into one (negative = the\n"
               "closest it stays clear); *> 5 cm* counts actor samples deeper than that. *Worst at* gives the tree or the\n"
               "actor's position (solid); the trees reached are listed under the table.\n\n"
               "| Card | Story | Plate | Trees | Trunk | Boughs | Solid | > 5 cm | Worst at |\n|---|---|---|---|---|---|---|---|---|\n");
    {
        int card = 0; ChoreoOut co;
        const char* kindName[] = {"trunk", "boughs", "solid"};
        std::vector<std::unique_ptr<SpruceShell>> shells(6);
        struct ActorShape { MeshData m; float reach = 0; };  // reach: farthest vertex from the root axis (bind, unscaled)
        std::map<uint64_t, ActorShape> meshes;  // actor meshes (Storybook) by group / model / variant / body
        struct TreeHit { float depth = -1e9f, height = 0; int kind = 1, actor = 0; double t = 0; uint32_t seed = 0; int call = 0; float band[3] = {-1e9f, -1e9f, -1e9f}; };
        std::string reached;
        for (auto c : kDeck) {
            double t0 = now();
            const SetData& d = s.world->set(c.plate, c.story, Style::Storybook);
            // Bucket the obstacles on a 2 m grid over the walking area (trees padded by the reach of a large animal).
            const float gx0 = -70, gz0 = -150, gc = 2; const int gnx = 70, gnz = 78;
            std::vector<std::vector<int>> grid(size_t(gnx) * gnz);
            for (size_t o = 0; o < d.obstacles.size(); o++) {
                const auto& ob = d.obstacles[o]; if (ob.kind != SetObstacle::Boughs) continue;
                float rr = ob.r * 1.25f + 3;
                int i0 = std::max(0, int((ob.c.x - rr - gx0) / gc)), i1 = std::min(gnx - 1, int((ob.c.x + rr - gx0) / gc));
                int j0 = std::max(0, int((ob.c.z - rr - gz0) / gc)), j1 = std::min(gnz - 1, int((ob.c.z + rr - gz0) / gc));
                for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) grid[size_t(j) * gnx + size_t(i)].push_back(int(o));
                if (ob.variant >= 0 && !shells[size_t(ob.variant)]) shells[size_t(ob.variant)] = std::make_unique<SpruceShell>(ob.variant);
            }
            std::map<int, TreeHit> hits;  // per tree (obstacle index)
            float deep[3] = {-1e9f, -1e9f, -1e9f}, worstAll = -1e9f; int over = 0; char where[160] = "-"; V3 deepAt[3];
            const bool calls = c.plate == 2 || c.plate == 4 || c.plate == 26 || c.plate == 29 || c.plate == 23;
            std::vector<V3> skin; std::vector<int> nearTrees;
            for (uint32_t seed = 1; seed <= 4; seed++) for (int call = 0; call < (calls ? 3 : 1); call++) for (double t = 0; t < 200; t += .5) {
                ChoreoIn ci; ci.story = c.story; ci.plate = c.plate; ci.time = t; ci.seed = seed * 2654435761u;
                ci.bearStart = call == 1 ? 0 : -1; ci.yetiStart = call == 2 ? 0 : -1;
                choreograph(ci, co);
                unsigned lastBody = 0;
                for (auto& a : co.actors) {
                    if (a.group == ActorGroup::Cast && a.model <= 8) lastBody = a.model;
                    if (a.opacity <= .01f || std::fabs(a.world.y) > .25f || isParticleActor(a.group, a.model) || a.group == ActorGroup::Ladder || a.group == ActorGroup::Tree) continue;
                    if (a.group == ActorGroup::Workshop && a.model >= 2) continue;  // the elves' ladder and ornaments
                    if (a.group == ActorGroup::Village && !((a.model >= 26 && a.model <= 29) || a.model >= 34)) continue;  // vehicles, harness, signs, props
                    int gi = int((a.world.x - gx0) / gc), gj = int((a.world.z - gz0) / gc);
                    if (gi < 0 || gj < 0 || gi >= gnx || gj >= gnz) continue;
                    const int who = int(a.group) * 1000 + int(a.model);
                    float ra = (a.group == ActorGroup::Wildlife ? .45f : .22f) * a.scale, deepest = -1e9f;
                    auto note = [&](int kind, float pen, V3 at, float height) {
                        if (pen > deep[kind]) { deep[kind] = pen; deepAt[kind] = at; }
                        deepest = std::max(deepest, pen);
                        if (pen > worstAll) {
                            worstAll = pen;
                            if (kind == 2) snprintf(where, sizeof where, "solid (%.1f, %.1f), t %.1f, seed %u%s, actor %d", at.x, at.z, t, seed, call == 1 ? " bears" : call == 2 ? " yeti" : "", who);
                            else snprintf(where, sizeof where, "%s (%.1f, %.1f) at %.2f m up, t %.1f, seed %u%s, actor %d", kindName[kind], at.x, at.z, height, t, seed, call == 1 ? " bears" : call == 2 ? " yeti" : "", who);
                        }
                    };
                    // Trees: the actor's own mesh against the real trunk and needles.
                    unsigned variant = a.group == ActorGroup::Wildlife ? a.member : 0, body = (a.group == ActorGroup::Cast && a.model >= 200) ? lastBody : 0;
                    uint64_t key = (uint64_t(a.group) << 48) | (uint64_t(a.model) << 32) | (uint64_t(variant) << 16) | body;
                    auto it = meshes.find(key);
                    if (it == meshes.end()) {
                        ActorShape sh{buildActorMesh(a.group, a.model, Style::Storybook, variant, body)};
                        for (auto& v : sh.m.v) sh.reach = std::max(sh.reach, std::sqrt(v.p[0] * v.p[0] + v.p[2] * v.p[2]));
                        it = meshes.emplace(key, std::move(sh)).first;
                    }
                    const float reach = (it->second.reach * 1.3f + .1f) * a.scale;  // posed limbs reach a little past the bind
                    nearTrees.clear();
                    for (int o : grid[size_t(gj) * gnx + size_t(gi)]) {
                        const auto& ob = d.obstacles[size_t(o)];
                        if (ob.variant >= 0 && dist2D(a.world, ob.c) < 3.6f * ob.sx + reach) nearTrees.push_back(o);
                    }
                    if (!nearTrees.empty()) {
                        M4 root = a.root(); skin.clear();
                        for (auto& v : it->second.m.v) {
                            V3 p0{v.p[0], v.p[1], v.p[2]}, p{};
                            float wsum = 0;
                            for (int k = 0; k < 4; k++) if (v.w[k] && v.b[k] < a.bones.size()) { float w = v.w[k] / 255.f; p = p + a.bones[v.b[k]].point(p0) * w; wsum += w; }
                            skin.push_back(root.point(wsum > 0 ? p * (1 / wsum) : p0));
                        }
                        for (int o : nearTrees) {
                            const auto& ob = d.obstacles[size_t(o)]; const SpruceShell& sh = *shells[size_t(ob.variant)];
                            const float out2 = (3.6f * ob.sx) * (3.6f * ob.sx);
                            float best[2] = {-1e9f, -1e9f}, bestY[2] = {}, band[3] = {-1e9f, -1e9f, -1e9f};
                            for (V3 w : skin) {
                                V3 dw = w - ob.c;
                                if (dw.x * dw.x + dw.z * dw.z > out2 || dw.y < 0) continue;
                                V3 l = ob.toTree.point(w);  // template metres (the 10 m spruce)
                                float r = std::sqrt(l.x * l.x + l.z * l.z), ang = std::atan2(l.z, l.x);
                                // Depth in world metres: from the vertex out along its template radius to the shell.
                                auto metres = [&](float dt) {
                                    if (dt < -1e8f) return dt;
                                    if (r < 1e-4f) return dt * ob.sx;
                                    float R = r + dt; float m = length(ob.toWorld.point({l.x * R / r, l.y, l.z * R / r}) - w);
                                    return dt > 0 ? m : -m;
                                };
                                float pb = metres(sh.depth(sh.bark, r, ang, l.y)), pn = metres(sh.depth(sh.needles, r, ang, l.y));
                                if (pb > best[0]) { best[0] = pb; bestY[0] = dw.y; }
                                if (pn > best[1]) { best[1] = pn; bestY[1] = dw.y; }
                                float& bb = band[dw.y < .3f ? 0 : dw.y < .8f ? 1 : 2]; bb = std::max(bb, std::max(pn, pb));
                            }
                            for (int kind = 0; kind < 2; kind++) {
                                if (best[kind] < -1e8f) continue;
                                note(kind, best[kind], ob.c, bestY[kind]);
                                auto& h = hits[o];
                                if (best[kind] > h.depth) { h.depth = best[kind]; h.height = bestY[kind]; h.kind = kind; h.actor = who; h.t = t; h.seed = seed; h.call = call; }
                                for (int b = 0; b < 3; b++) h.band[b] = std::max(h.band[b], band[b]);
                            }
                        }
                    }
                    if (d.solids) note(2, ra - std::max(0.f, d.solids->at(a.world.x, a.world.z) - SolidField::cell * .5f), a.world, 0);
                    if (deepest > .05f) over++;
                }
            }
            auto cm = [&](int k) {
                char b[48]; float v = deep[k];
                if (v < -1e8f) snprintf(b, sizeof b, "-"); else if (v > .05f) snprintf(b, sizeof b, "%.0f cm (%.1f, %.1f)", v * 100, deepAt[k].x, deepAt[k].z); else snprintf(b, sizeof b, "%.0f cm", v * 100);
                return std::string(b);
            };
            size_t trees = 0; for (auto& ob : d.obstacles) trees += ob.kind == SetObstacle::Boughs;
            fprintf(f, "| %d | %d | %d | %zu | %s | %s | %s | %d | %s |\n", card, c.story, c.plate, trees, cm(0).c_str(), cm(1).c_str(), cm(2).c_str(),
                    over, worstAll > 0 ? where : "-");
            for (auto& [o, h] : hits) {
                if (h.depth <= .05f) continue;
                const auto& ob = d.obstacles[size_t(o)]; char line[320];
                auto bandCm = [&](int b) { char s2[16]; if (h.band[b] < -1e8f) snprintf(s2, sizeof s2, "-"); else snprintf(s2, sizeof s2, "%.0f", std::max(0.f, h.band[b]) * 100); return std::string(s2); };
                snprintf(line, sizeof line, "- Card %d (story %d, plate %d): the %.1f m tree at (%.2f, %.2f): %.0f cm into its %s, %.2f m up; actor %d, t %.1f, seed %u%s. "
                         "Deepest by height: %s / %s / %s cm (below 0.3 m / 0.3-0.8 m / above)\n",
                         card, c.story, c.plate, ob.sy * 10 * 1.08f /* the Storybook spruce's top */, ob.c.x, ob.c.z, h.depth * 100, kindName[h.kind], h.height, h.actor, h.t, h.seed, h.call == 1 ? ", bear call" : h.call == 2 ? ", Yeti call" : "",
                         bandCm(0).c_str(), bandCm(1).c_str(), bandCm(2).c_str());
                reached += line;
            }
            printf("obstacles card %2d done %.1fs\n", card, now() - t0); fflush(stdout);
            card++;
        }
        fprintf(f, "\nTrees reached deeper than 5 cm:\n\n%s", reached.empty() ? "- none\n" : reached.c_str());
    }
    }  // obstacles
    fclose(f);
    return 0;
}

// actors <story> <plate> <seed> <time> [bears|yeti]: every actor the choreography emits (and the elf trees), for
// diagnosis; the optional call starts at time 0, as in the study.
static int actors(int argc, wchar_t** argv) {
    ChoreoIn ci; ci.story = _wtoi(argv[2]); ci.plate = _wtoi(argv[3]); ci.seed = uint32_t(wcstoul(argv[4], nullptr, 10)); ci.time = _wtof(argv[5]);
    if (argc >= 7) { std::wstring call = argv[6]; if (call == L"bears") ci.bearStart = 0; else if (call == L"yeti") ci.yetiStart = 0; }
    ChoreoOut co; choreograph(ci, co);
    const char* gn[] = {"Wildlife", "Village", "Cast", "Workshop", "Rink", "Ladder", "Tree"};
    printf("story %d plate %d seed %u t %.2f: %zu actors, guest %d\n", ci.story, ci.plate, ci.seed, ci.time, co.actors.size(), co.guest);
    for (auto& a : co.actors) {
        V3 p = co.lens.project(a.world);
        printf("  %-8s %3u #%u  world (%7.2f, %5.2f, %7.2f)  px (%6.0f, %5.0f)  scale %.2f  yaw %5.2f  opacity %.2f\n", gn[int(a.group)], a.model, a.member,
               a.world.x, a.world.y, a.world.z, p.x, p.y, a.scale, a.yaw, a.opacity);
        if (isBody(a.group, a.model) && a.group != ActorGroup::Wildlife) {  // people: hip, knee and sole heights
            const auto& b = bindOf(a.group, a.model);
            if (std::fabs(b[17].y) < .05f)
                printf("           hips %.2f / %.2f  knees %.2f / %.2f  soles %.3f / %.3f m\n", a.point(b[3], 3).y, a.point(b[9], 9).y,
                       a.point(b[4], 4).y, a.point(b[10], 10).y, a.point(b[17], 5).y, a.point(b[18], 11).y);
        }
    }
    for (auto& t : co.elfTrees) printf("  elf tree (%.2f, %.2f, %.2f) scale %.2f clock %.2f lamps %d moving %zu\n", t.pos.x, t.pos.y, t.pos.z, t.scale, t.clock, elfLampsLit(t.clock), t.moving.size());
    return 0;
}

// gait <out.md> [seconds]: motion study of walking people on every deck card. A person walks while their root moves
// faster than 0.25 m/s. At 30 Hz it samples the knee flexion (angle between thigh and shin) of the stance leg (lower
// sole) and the swing leg, the stance leg's extension (hip-to-ankle over thigh + shin), the pelvis height over the
// straight-leg standing height, and the trunk's forward lean; adults (head bind >= 1.32 m), children and elves apart.
static int gaitStudy(int argc, wchar_t** argv) {
    std::wstring out = argv[2];
    double seconds = argc > 3 ? _wtof(argv[3]) : 90.0;
    struct Acc { std::vector<double> stanceKnee, swingKnee, ext, pelvis, lean; size_t samples = 0; };
    std::map<std::string, Acc> byCard; Acc cls[3];   // adult, child, elf
    const char* clsName[3] = {"Adults", "Children", "Elves"};
    auto isHuman = [](const ActorDraw& d) {
        return (d.group == ActorGroup::Cast && (d.model <= 8 || (d.model >= 22 && d.model <= 24))) ||
               (d.group == ActorGroup::Village && ((d.model >= 26 && d.model <= 29) || d.model == 34 || d.model == 35)) ||
               (d.group == ActorGroup::Workshop && d.model <= 1);
    };
    auto deg = [](float r) { return double(r) * 180.0 / 3.14159265; };
    auto angle = [](V3 a, V3 b) { float c = dot(normalize(a), normalize(b)); return std::acos(std::clamp(c, -1.f, 1.f)); };
    for (const Card& card : deckCards()) {
        Story st = card.story;
        if (st == Story::ShoreSkate || st == Story::Pond || st == Story::Sleigh || st == Story::Express || st == Story::Peek || card.plate == 32) continue;
        char key[64]; snprintf(key, sizeof key, "%s (%d/%d)", title(st), int(st), card.plate);
        std::map<uint64_t, V3> last;
        const double dt = 1.0 / 30.0;
        for (double t = 0; t < seconds; t += dt) {
            ChoreoIn ci; ci.story = int(st); ci.plate = card.plate; ci.seed = 12345; ci.time = t;
            ChoreoOut co; choreograph(ci, co);
            std::map<uint64_t, V3> now;
            for (auto& a : co.actors) {
                if (!isHuman(a)) continue;
                uint64_t id = (uint64_t(a.group) << 40) | (uint64_t(a.model) << 20) | a.member;
                now[id] = a.world;
                auto it = last.find(id);
                if (it == last.end() || length(a.world - it->second) / dt < .25f || length(a.world - it->second) / dt > 4.f) continue;
                const auto& b = bindOf(a.group, a.model);
                int c = a.group == ActorGroup::Workshop ? 2 : b[2].y >= 1.32f ? 0 : 1;
                V3 hip[2] = {a.point(b[3], 3), a.point(b[9], 9)}, knee[2] = {a.point(b[4], 4), a.point(b[10], 10)};
                V3 ankle[2] = {a.point(b[5], 5), a.point(b[11], 11)}, sole[2] = {a.point(b[17], 5), a.point(b[18], 11)};
                int s = sole[0].y <= sole[1].y ? 0 : 1;
                float l1 = length(b[4] - b[3]) * a.scale, l2 = length(b[5] - b[4]) * a.scale;
                double stanceKnee = deg(angle(knee[s] - hip[s], ankle[s] - knee[s])), swingKnee = deg(angle(knee[1 - s] - hip[1 - s], ankle[1 - s] - knee[1 - s]));
                double ext = length(ankle[s] - hip[s]) / (l1 + l2);
                float standH = ((b[3].y + b[9].y) * .5f - b[17].y) * a.scale;
                double pelvis = ((hip[0].y + hip[1].y) * .5f - sole[s].y) / standH;
                if (pelvis < .8) continue;   // seated and carried along (cutter, sled riders)
                V3 up = a.root().point(a.bones[1].point(b[2])) - a.root().point(a.bones[1].point(b[1]));
                V3 fwd{std::sin(a.yaw), 0, std::cos(a.yaw)};
                // Lean relative to the bind pose (whose head may already sit a little ahead of the chest).
                double lean = deg(std::atan2(dot(up, fwd), up.y)) - deg(std::atan2(b[2].z - b[1].z, b[2].y - b[1].y));
                for (Acc* acc : {&cls[c], c == 0 ? &byCard[key] : nullptr}) {
                    if (!acc) continue;
                    acc->stanceKnee.push_back(stanceKnee); acc->swingKnee.push_back(swingKnee); acc->ext.push_back(ext);
                    acc->pelvis.push_back(pelvis); acc->lean.push_back(lean); acc->samples++;
                }
            }
            last = std::move(now);
        }
    }
    FILE* f = nullptr; if (_wfopen_s(&f, out.c_str(), L"w") != 0 || !f) { printf("cannot write output\n"); return 1; }
    auto row = [&](const char* name, const Acc& a) {
        if (a.samples == 0) return;
        size_t over = 0; for (double k : a.stanceKnee) over += k > 25.0;
        fprintf(f, "| %s | %zu | %.1f | %.1f / %.1f | %.1f %% | %.1f | %.3f | %.3f (%.3f-%.3f) | %.1f |\n", name, a.samples, pct(a.stanceKnee, 50), pct(a.stanceKnee, 10),
                pct(a.stanceKnee, 90), 100.0 * double(over) / double(a.samples), pct(a.swingKnee, 95), pct(a.ext, 50), pct(a.pelvis, 50), pct(a.pelvis, 10),
                pct(a.pelvis, 90), pct(a.lean, 50));
    };
    fprintf(f, "Walking samples at 30 Hz over %.0f s of every deck card (seed 12345). Seated riders (pelvis below 0.8 of standing) are left out.\n\n", seconds);
    fprintf(f, "| Group | Samples | Stance knee median (deg) | p10 / p90 | Stance knee > 25 deg | Swing knee p95 (deg) | Stance leg extension | Pelvis height / standing (p10-p90) | Trunk lean vs bind (deg) |\n");
    fprintf(f, "|---|---:|---:|---:|---:|---:|---:|---:|---:|\n");
    for (int c = 0; c < 3; c++) row(clsName[c], cls[c]);
    fprintf(f, "\nAdults by card:\n\n");
    fprintf(f, "| Card | Samples | Stance knee median (deg) | p10 / p90 | Stance knee > 25 deg | Swing knee p95 (deg) | Stance leg extension | Pelvis height / standing (p10-p90) | Trunk lean vs bind (deg) |\n");
    fprintf(f, "|---|---:|---:|---:|---:|---:|---:|---:|---:|\n");
    for (auto& [k, a] : byCard) row(k.c_str(), a);
    fclose(f);
    printf("adults %zu, children %zu, elves %zu samples; adult stance knee median %.1f deg, pelvis %.3f\n", cls[0].samples, cls[1].samples, cls[2].samples,
           pct(cls[0].stanceKnee, 50), pct(cls[0].pelvis, 50));
    return 0;
}

// backdrop-wait: while a worker thread builds every other backdrop (the player's preparer), the main thread keeps
// asking for one that is already built (the render thread, every frame) and reports how long those requests waited.
static int backdropWait() {
    Gpu gpu; gpu.create(false);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    backdropTexture(gpu, 1);
    std::atomic<bool> done{false}; double buildMs = 0;
    std::thread worker([&] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        double t0 = now();
        for (int id = 2; id <= 15; id++) backdropTexture(gpu, id);
        buildMs = (now() - t0) * 1e3; done = true;
        CoUninitialize();
    });
    std::vector<double> waits;
    while (!done) { double t0 = now(); backdropTexture(gpu, 1); waits.push_back((now() - t0) * 1e3); }
    worker.join();
    printf("built 14 backdrops in %.0f ms on a worker; %zu requests for a ready one: median %.3f ms, p99 %.3f ms, max %.1f ms\n", buildMs,
           waits.size(), pct(waits, 50), pct(waits, 99), waits.empty() ? 0. : *std::max_element(waits.begin(), waits.end()));
    return 0;
}

// route <seed> [count]: lists a seeded route's transitions and verifies all anti-repetition and weight rules.
static int routeStudy(int argc, wchar_t** argv) {
    uint32_t seed = uint32_t(wcstoul(argv[2], nullptr, 0));
    int count = argc >= 4 ? std::max(1, _wtoi(argv[3])) : 41;
    JourneyClock jc(seed);
    int catCount[3] = {}, idCount[int(Transition::Count)] = {};
    int consecWipe = 0, consecMatch = 0, repeat5 = 0;
    std::vector<Transition> hist;
    printf("Seed %u: %d card transitions\n", seed, count);
    printf(" #  From (s/p)   To (s/p)     Transition               Category           Extra\n");
    for (int i = 0; i < count; ++i) {
        Card from = jc.now.card;
        jc.cue();
        Card to = jc.incoming.card;
        FadePlan fp = jc.fade;
        catCount[int(transitionCategory(fp.id))]++;
        idCount[int(fp.id)]++;
        if (!hist.empty()) {
            if (isActorWipe(hist.back()) && isActorWipe(fp.id)) consecWipe++;
            if (hist.back() == Transition::MatchCut && fp.id == Transition::MatchCut) consecMatch++;
        }
        int win = std::min<int>(int(hist.size()), 5);
        for (int k = int(hist.size()) - win; k < int(hist.size()); ++k) if (hist[size_t(k)] == fp.id) repeat5++;
        hist.push_back(fp.id);
        char ex[64] = "";
        if (fp.id == Transition::MatchCut && fp.anchorCategory >= 0) {
            snprintf(ex, sizeof ex, "%s (%.2f,%.2f)->(%.2f,%.2f)", anchorName(AnchorCategory(fp.anchorCategory)), fp.extra[0], fp.extra[1], fp.extra[2], fp.extra[3]);
        } else if (isActorWipe(fp.id)) {
            snprintf(ex, sizeof ex, "dir %s", fp.wipeDir > 0 ? "L->R" : "R->L");
        }
        if (i < 60) {
            printf("%2d  %2d/%2d %-6.6s -> %2d/%2d %-6.6s  %-22s  %-17s  %s\n", i + 1,
                   int(from.story), from.plate, title(from.story), int(to.story), to.plate, title(to.story),
                   transitionName(fp.id), categoryName(transitionCategory(fp.id)), ex);
        }
        jc.finish();
    }
    printf("\nCategory share over %d fades: Atmospheric %.1f%% (%d), ActorWipe %.1f%% (%d), MatchCut/Postcard %.1f%% (%d)\n",
           count, 100.0 * catCount[0] / count, catCount[0], 100.0 * catCount[1] / count, catCount[1], 100.0 * catCount[2] / count, catCount[2]);
    printf("Anti-repetition checks: consecutive ActorWipes = %d, consecutive MatchCuts = %d, repeats within 5 = %d\n",
           consecWipe, consecMatch, repeat5);
    printf("Per-transition counts:\n");
    for (int i = 0; i < int(Transition::Count); ++i) {
        printf("  %2d %-22s %3d (%.1f%%)\n", i, transitionName(Transition(i)), idCount[i], 100.0 * idCount[i] / count);
    }
    return (consecWipe || consecMatch || repeat5) ? 3 : 0;
}

// Helper: renders one transition contact sheet using an existing Studio.
static void renderTransitionSheet(Studio& s, const std::wstring& out, int tid, int s0, int p0, int s1, int p1, Style st, uint32_t seed, int frames) {
    Card c0{Story(s0), p0, shuffleKey(seed ^ 0x1111u)}, c1{Story(s1), p1, shuffleKey(seed ^ 0x2222u)};
    FadePlan fp = (tid >= 0) ? makeFadePlan(Transition(tid), c0, c1, seed) : FadePlan{};

    int cols = frames <= 4 ? 2 : 4, rows = (frames + cols - 1) / cols;
    int tw = 480, th = tw * 600 / 1280, W = cols * tw, H = rows * th;
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr; HDC dc = CreateCompatibleDC(nullptr); HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, bmp); SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr);
    HFONT font = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    SelectObject(dc, font); SetBkMode(dc, OPAQUE); SetBkColor(dc, RGB(0, 0, 0)); SetTextColor(dc, RGB(255, 240, 200));

    double tStart0 = s0 == 16 ? 200.0 : 14.0, tStart1 = s1 == 16 ? 200.0 : 14.0;
    double dur = tid < 0 ? 0.8 : JourneyClock::fadeSeconds;
    bool outFrozen = false;
    for (int fIdx = 0; fIdx < frames; ++fIdx) {
        float u = (frames == 1) ? 0.5f : (0.04f + 0.92f * float(fIdx) / float(frames - 1));
        double phase = u * dur;
        PostcardIn in0; in0.story = s0; in0.plate = p0; in0.time = tStart0 + phase; in0.seed = c0.seed; in0.style = (tid < 0) ? (st == Style::Storybook ? Style::Miniature : Style::Storybook) : st; in0.quality = gToolQuality; in0.evening = 300 + phase; in0.showKey = 7; in0.frameIndex = uint32_t(fIdx + 1);
        PostcardIn in1; in1.story = s1; in1.plate = p1; in1.time = tStart1 + phase; in1.seed = c1.seed; in1.style = st; in1.quality = gToolQuality; in1.evening = 300 + phase; in1.showKey = 7; in1.frameIndex = uint32_t(fIdx + 1);
        RenderReuse outReuse = RenderReuse::None;
        if (tid >= 0 && u > 0.6f) { outReuse = outFrozen ? RenderReuse::Frozen : RenderReuse::Capture; outFrozen = true; }
        FrameDesc f0, f1;
        s.world->compose(f0, in0); s.r->render(f0, 0, uint32_t(fIdx + 1), outReuse);
        s.world->compose(f1, in1); s.r->render(f1, 1, uint32_t(fIdx + 1));

        TransitionParams tr;
        tr.id = tid;
        tr.progress = u;
        tr.seed = fp.shaderSeed;
        tr.style = st;
        tr.time = float(300.0 + phase);
        for (int k = 0; k < 4; ++k) tr.extra[k] = fp.extra[k];
        if (tid >= 0 && isActorWipe(Transition(tid))) {
            FrameDesc wf; float edgeX = 0.5f, soft = 0.085f;
            s.world->composeWipe(wf, Transition(tid), u, fp.wipeDir, seed, st, edgeX, soft);
            s.r->renderWipe(wf, uint32_t(fIdx + 1));
            tr.extra[0] = edgeX; tr.extra[1] = fp.wipeDir; tr.extra[2] = soft;
            tr.extra[3] = (Transition(tid) == Transition::WipeSantaSleigh) ? 1.f : 0.f;
            tr.hasWipe = true;
        }

        std::vector<uint8_t> px;
        s.r->readbackTransition(tr, px);
        for (size_t p = 0; p < px.size(); p += 4) std::swap(px[p], px[p + 2]);
        BITMAPINFO sb = bi; sb.bmiHeader.biWidth = s.r->width(); sb.bmiHeader.biHeight = -s.r->height();
        int x = (fIdx % cols) * tw, y = (fIdx / cols) * th;
        StretchDIBits(dc, x, y, tw, th, 0, 0, s.r->width(), s.r->height(), px.data(), &sb, DIB_RGB_COLORS, SRCCOPY);
        wchar_t lbl[128];
        const char* tname = tid < 0 ? "Style switch (S)" : transitionName(Transition(tid));
        swprintf(lbl, 128, L" %hs [%hs] t=%.2f ", tname, st == Style::Miniature ? "Mini" : "Story", u);
        TextOutW(dc, x + 3, y + 2, lbl, int(wcslen(lbl)));
    }
    GdiFlush();
    std::vector<uint8_t> rgba(size_t(W) * H * 4); const uint8_t* src = (const uint8_t*)bits;
    for (size_t p = 0; p < rgba.size(); p += 4) { rgba[p] = src[p + 2]; rgba[p + 1] = src[p + 1]; rgba[p + 2] = src[p]; rgba[p + 3] = 255; }
    SelectObject(dc, old); DeleteObject(font); DeleteObject(bmp); DeleteDC(dc);
    writeImage(out, W, H, rgba, .90f);
    printf("transition %s [%s] -> %ls (%dx%d)\n", tid < 0 ? "style-switch" : transitionKey(Transition(tid)), st == Style::Miniature ? "Mini" : "Story", out.c_str(), W, H);
    fflush(stdout);
}

// transition <out.jpg> <id|name> <s0> <p0> <s1> <p1> <style> [seed] [frames]:
// Renders a labelled 4-column contact sheet of frames across a 3.2 s transition.
static int transitionSheet(int argc, wchar_t** argv) {
    if (argc < 9) { printf("usage: wp-tool transition out.jpg <id|name> s0 p0 s1 p1 style [seed] [frames]\n"); return 1; }
    std::wstring out = argv[2];
    char keyBuf[64]{}; WideCharToMultiByte(CP_UTF8, 0, argv[3], -1, keyBuf, sizeof keyBuf, nullptr, nullptr);
    int tid = parseTransition(keyBuf);
    if (tid < -1 || tid >= int(Transition::Count)) { printf("unknown transition: %s\n", keyBuf); return 1; }
    int s0 = _wtoi(argv[4]), p0 = _wtoi(argv[5]), s1 = _wtoi(argv[6]), p1 = _wtoi(argv[7]);
    Style st = _wtoi(argv[8]) ? Style::Miniature : Style::Storybook;
    uint32_t seed = argc > 9 ? uint32_t(wcstoul(argv[9], nullptr, 0)) : 42u;
    int frames = argc > 10 ? std::clamp(_wtoi(argv[10]), 2, 16) : 8;
    Studio s(1280, 600, 4);
    renderTransitionSheet(s, out, tid, s0, p0, s1, p1, st, seed, frames);
    return 0;
}

// transition-batch <dir> [shaders|wipes|matchcut|all]: renders contact sheets in both styles using one Studio.
static int transitionBatch(int argc, wchar_t** argv) {
    std::wstring dir = argv[2];
    std::wstring mode = argc >= 4 ? argv[3] : L"shaders";
    CreateDirectoryW(dir.c_str(), nullptr);
    Studio s(1280, 600, 4);
    auto runOne = [&](int tid, int s0, int p0, int s1, int p1, uint32_t seed, const wchar_t* tag = nullptr) {
        for (int st = 0; st < 2; ++st) {
            wchar_t path[260];
            if (tag) swprintf(path, 260, L"%s\\%s_s%d.jpg", dir.c_str(), tag, st);
            else if (tid < 0) swprintf(path, 260, L"%s\\00_styleswitch_s%d.jpg", dir.c_str(), st);
            else swprintf(path, 260, L"%s\\%02d_%hs_s%d.jpg", dir.c_str(), tid, transitionKey(Transition(tid)), st);
            renderTransitionSheet(s, path, tid, s0, p0, s1, p1, st ? Style::Miniature : Style::Storybook, seed, 8);
        }
    };
    if (mode == L"shaders" || mode == L"all") {
        // Style switch check (same card, Storybook <-> Miniature)
        runOne(-1, 2, 4, 2, 4, 42);
        // All 10 shader transitions (Cathedral Valley night -> Ribbon Rink festive ice)
        for (int id = 0; id <= 9; ++id) runOne(id, 2, 4, 15, 13, 42u + uint32_t(id) * 17u);
    }
    if (mode == L"wipes" || mode == L"all") {
        // All 6 foreground 3D actor wipes (Cathedral Valley -> Ribbon Rink)
        for (int id = 11; id <= 16; ++id) runOne(id, 2, 4, 15, 13, 100u + uint32_t(id) * 19u);
    }
    if (mode == L"matchcut" || mode == L"all") {
        // Match-Cut Object Zoom across all 4 anchor categories (Tree, Present, Water, Animal)
        runOne(10, 2, 4, 16, 22, 71u, L"10_matchcut_tree");
        runOne(10, 0, 3, 7, 25, 73u, L"10_matchcut_present");
        runOne(10, 0, 1, 1, 23, 79u, L"10_matchcut_water");
        runOne(10, 1, 23, 2, 4, 83u, L"10_matchcut_animal");
    }
    return 0;
}

// bench-wipe <id|name> [style] [w] [h] [msaa] [frames] [per-frame csv]: measures GPU + CPU frame time during a fade
// (Deer 2/4 -> Ribbon Rink 15/13: outgoing card, incoming card, foreground actor wipe pass, PS_Blend), waiting for the GPU
// between stages. The outgoing card freezes its shadows and reflection after 60 % progress, as in the player.
static int benchWipe(int argc, wchar_t** argv) {
    char keyBuf[64]{}; WideCharToMultiByte(CP_UTF8, 0, argv[2], -1, keyBuf, sizeof keyBuf, nullptr, nullptr);
    int tid = parseTransition(keyBuf);
    if (tid < 0 || tid >= int(Transition::Count)) { printf("unknown transition: %s\n", keyBuf); return 1; }
    Style st = argc > 3 && _wtoi(argv[3]) ? Style::Miniature : Style::Storybook;
    int w = argc > 4 ? _wtoi(argv[4]) : 1280, h = argc > 5 ? _wtoi(argv[5]) : 600;
    int msaa = argc > 6 ? _wtoi(argv[6]) : 4, frames = argc > 7 ? _wtoi(argv[7]) : 60;
    FILE* csv = argc > 8 ? openCsv(argv[8]) : nullptr;

    Studio s(w, h, msaa);
    printf("bench-wipe %s (%s), %dx%d MSAA %d, %s, %s\n", transitionName(Transition(tid)), s.gpu.warp ? "WARP" : "hardware",
           w, h, s.r->sampleCount(), styleName(st), qualityName(s.r->currentQuality()));
    PostcardIn in0; in0.story = 2; in0.plate = 4; in0.seed = 11; in0.style = st; in0.quality = gToolQuality; in0.evening = 300; in0.showKey = 7;
    PostcardIn in1; in1.story = 15; in1.plate = 13; in1.seed = 22; in1.style = st; in1.quality = gToolQuality; in1.evening = 300; in1.showKey = 7;
    s.world->prepare(in0, 10, 20); s.world->prepare(in1, 10, 20);
    if (isActorWipe(Transition(tid))) s.world->prepareWipe(Transition(tid), st, 42u);

    GpuWait sync(s.gpu);

    std::vector<double> outMs, inMs, wipeMs, blendMs, totalMs, totalEarly, totalLate, captureMs;
    // Mean GPU pass times per card: [outgoing, incoming][before 60 %, after 60 %].
    std::map<std::string, double> pass[2][2]; int passN[2] = {};
    bool frozen = false;
    s.r->profiling = true;
    if (csv) fprintf(csv, "frame,progress,outgoing_reuse,outgoing_ms,incoming_ms,wipe_ms,blend_ms,total_ms\n");
    for (int i = 0; i < frames + 5; ++i) {
        float u = 0.08f + 0.84f * float(i % std::max(frames, 1)) / float(std::max(frames, 1));
        in0.time = 14.0 + u * 3.2; in1.time = 14.0 + u * 3.2;
        RenderReuse outReuse = RenderReuse::None;
        if (u > 0.6f) { outReuse = frozen ? RenderReuse::Frozen : RenderReuse::Capture; frozen = true; }
        else frozen = false;
        const int late = u > 0.6f ? 1 : 0;
        double t0 = now();
        FrameDesc f0, f1;
        s.world->compose(f0, in0); s.r->render(f0, 0, uint32_t(i), outReuse);
        sync();
        double t1 = now();
        s.r->readTimings();
        auto t0Passes = s.r->timings;
        s.world->compose(f1, in1); s.r->render(f1, 1, uint32_t(i));
        sync();
        double t2 = now();
        s.r->readTimings();
        TransitionParams tr; tr.id = tid; tr.progress = u; tr.seed = 42.f; tr.style = st; tr.time = float(300.0 + u * 3.2);
        if (isActorWipe(Transition(tid))) {
            FrameDesc wf; float edgeX = 0.5f, soft = 0.085f;
            s.world->composeWipe(wf, Transition(tid), u, 1.f, 42u, st, edgeX, soft);
            s.r->renderWipe(wf, uint32_t(i));
            tr.extra[0] = edgeX; tr.extra[1] = 1.f; tr.extra[2] = soft;
            tr.extra[3] = (Transition(tid) == Transition::WipeSantaSleigh) ? 1.f : 0.f;
            tr.hasWipe = true;
        }
        sync();
        double t3 = now();
        s.r->presentOffscreen(tr);
        sync();
        double t4 = now();
        if (i >= 5) {
            outMs.push_back((t1 - t0) * 1e3); inMs.push_back((t2 - t1) * 1e3);
            wipeMs.push_back((t3 - t2) * 1e3); blendMs.push_back((t4 - t3) * 1e3);
            totalMs.push_back((t4 - t0) * 1e3);
            (late ? totalLate : totalEarly).push_back(totalMs.back());
            if (outReuse == RenderReuse::Capture) captureMs.push_back(totalMs.back());
            for (auto& [n, ms] : t0Passes) pass[0][late][n] += ms;
            for (auto& [n, ms] : s.r->timings) pass[1][late][n] += ms;
            passN[late]++;
            if (csv) fprintf(csv, "%d,%.4f,%s,%.3f,%.3f,%.3f,%.3f,%.3f\n", i - 5, u,
                             outReuse == RenderReuse::None ? "live" : outReuse == RenderReuse::Capture ? "capture" : "frozen",
                             outMs.back(), inMs.back(), wipeMs.back(), blendMs.back(), totalMs.back());
        }
    }
    if (csv) fclose(csv);
    auto line = [](const char* name, const std::vector<double>& v) {
        printf("  %-9s median %7.2f  p95 %7.2f  p99 %7.2f ms\n", name, pct(v, 50), pct(v, 95), pct(v, 99));
    };
    line("outgoing", outMs); line("incoming", inMs); line("wipe", wipeMs); line("blend", blendMs); line("total", totalMs);
    line("<= 60 %", totalEarly); line("> 60 %", totalLate);
    if (!captureMs.empty()) printf("  capture frames: max %.2f ms (%zu)\n", *std::max_element(captureMs.begin(), captureMs.end()), captureMs.size());
    printf("  GPU passes (ms)    out<=60  out>60   in<=60   in>60\n");
    for (auto& [n, ms] : pass[1][0]) {
        auto get = [&](int c, int l) { auto it = pass[c][l].find(n); return it == pass[c][l].end() || !passN[l] ? 0. : it->second / passN[l]; };
        printf("  %-16s %7.2f %7.2f %8.2f %7.2f\n", n.c_str(), get(0, 0), get(0, 1), get(1, 0), get(1, 1));
    }
    // Same summary line as before for continuity.
    printf("  two cards median %.2f ms | wipe pass median %.2f ms | blend median %.2f ms | total %.2f ms (%.1f fps) | total p95 %.2f ms\n",
           pct([&] { std::vector<double> v; for (size_t k = 0; k < outMs.size(); k++) v.push_back(outMs[k] + inMs[k]); return v; }(), 50),
           pct(wipeMs, 50), pct(blendMs, 50), pct(totalMs, 50), 1000.0 / std::max(pct(totalMs, 50), 0.01), pct(totalMs, 95));
    return 0;
}

// auto-bench [warp] [sim_ms]: runs the player's startup Ribbon Rink (15/13) hardware test and prints the selected tier.
static int autoBench(int argc, wchar_t** argv) {
    bool forceWarp = argc >= 3 && std::wstring(argv[2]) == L"warp";
    double tInit0 = now();
    Studio s(1280, 600, 4, forceWarp);
    s.r->setQuality(Quality::Medium);
    if (s.gpu.softwareAdapter) {
        printf("Adapter: %ls (softwareAdapter=true, VRAM=%zu MB)\n", s.gpu.adapterName.c_str(), s.gpu.dedicatedVramMB);
        printf("Selected tier: %s (instant software-renderer fast path in %.2f s)\n", qualityName(Quality::Low), now() - tInit0);
        return 0;
    }
    GpuWait sync(s.gpu);
    ComPtr<ID3D11Query> qDj, qA, qB;
    { D3D11_QUERY_DESC qd{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; s.gpu.dev->CreateQuery(&qd, &qDj); }
    { D3D11_QUERY_DESC qd{D3D11_QUERY_TIMESTAMP, 0}; s.gpu.dev->CreateQuery(&qd, &qA); s.gpu.dev->CreateQuery(&qd, &qB); }

    PostcardIn bin; bin.story = int(Story::Rink); bin.plate = 13; bin.time = 10.0; bin.seed = 12345u;
    bin.evening = 300.0; bin.showKey = 7u; bin.style = Style::Storybook; bin.quality = Quality::Medium;
    TransitionParams btr; btr.id = -1; btr.progress = 0.f; btr.style = Style::Storybook; btr.quality = Quality::Medium;

    double tBench0 = now();
    bool earlyLow = false;
    for (int w = 0; w < 3; ++w) {
        bin.time = 10.0 + w / 60.0; bin.frameIndex = uint32_t(w);
        double tw0 = now();
        FrameDesc bf; s.world->compose(bf, bin);
        s.r->render(bf, 0, uint32_t(w));
        s.r->presentOffscreen(btr);
        sync();
        double wms = (now() - tw0) * 1e3;
        if (w == 2 && wms > 160.0) { earlyLow = true; break; }
    }
    double medMs = 90.0;
    std::vector<double> samplesMs;
    if (!earlyLow) {
        double loop0 = now();
        for (int k = 0; k < 8; ++k) {
            bin.time = 10.1 + k / 60.0; bin.frameIndex = uint32_t(10 + k);
            FrameDesc bf; s.world->compose(bf, bin);
            double f0 = now();
            s.gpu.ctx->Begin(qDj.Get()); s.gpu.ctx->End(qA.Get());
            s.r->render(bf, 0, uint32_t(10 + k));
            s.r->presentOffscreen(btr);
            s.gpu.ctx->End(qB.Get()); s.gpu.ctx->End(qDj.Get());
            sync();
            double gpuMs = (now() - f0) * 1e3;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{}; UINT64 a = 0, b = 0;
            if (s.gpu.ctx->GetData(qDj.Get(), &dj, sizeof dj, 0) == S_OK && !dj.Disjoint && dj.Frequency > 0 &&
                s.gpu.ctx->GetData(qA.Get(), &a, sizeof a, 0) == S_OK && s.gpu.ctx->GetData(qB.Get(), &b, sizeof b, 0) == S_OK && b >= a) {
                gpuMs = double(b - a) * 1e3 / double(dj.Frequency);
            }
            samplesMs.push_back(gpuMs);
            if (now() - loop0 > 0.65 && samplesMs.size() >= 4) break;
        }
        size_t startIdx = samplesMs.size() >= 4 ? samplesMs.size() / 2 : 0;
        std::vector<double> settled(samplesMs.begin() + ptrdiff_t(startIdx), samplesMs.end());
        medMs = pct(settled, 50);
    }
    constexpr double kLowCutoffMs = 1000.0 / 24.0;
    Quality chosen = medMs <= 11.0 ? Quality::High : (medMs <= kLowCutoffMs ? Quality::Medium : Quality::Low);
    printf("Adapter: %ls (VRAM=%zu MB)\n", s.gpu.adapterName.c_str(), s.gpu.dedicatedVramMB);
    printf("Ribbon Rink (15/13 @ 1280x600 Medium): %zu timed frames, median %.2f ms (%.1f fps), benchmark elapsed %.2f s\n",
           samplesMs.size(), medMs, 1000.0 / std::max(medMs, 0.01), now() - tBench0);
    printf("Selected tier: %s (thresholds: High <= 11.0 ms [>= 90 fps], Medium <= 41.67 ms [>= 24 fps], Low > 41.67 ms [< 24 fps])\n", qualityName(chosen));
    return 0;
}

static Quality parseQualityToken(const std::wstring& s, bool& ok) {
    ok = true;
    if (s == L"low" || s == L"0") return Quality::Low;
    if (s == L"medium" || s == L"med" || s == L"1") return Quality::Medium;
    if (s == L"high" || s == L"2") return Quality::High;
    ok = false;
    return Quality::Medium;
}

int wmain(int argc, wchar_t** argv) {
    try {
        char qEnv[32]{};
        if (GetEnvironmentVariableA("WP_QUALITY", qEnv, sizeof qEnv) > 0) {
            std::wstring ws; for (int k = 0; qEnv[k]; ++k) ws += wchar_t(towlower(qEnv[k]));
            bool ok = false; Quality q = parseQualityToken(ws, ok);
            if (ok) { gToolQuality = q; gHasToolQuality = true; }
        }
        std::vector<wchar_t*> filtered;
        filtered.push_back(argv[0]);
        for (int i = 1; i < argc; ++i) {
            std::wstring a = argv[i];
            for (auto& ch : a) ch = wchar_t(towlower(ch));
            if ((a == L"--quality" || a == L"/quality") && i + 1 < argc) {
                std::wstring v = argv[++i];
                for (auto& ch : v) ch = wchar_t(towlower(ch));
                bool ok = false; Quality q = parseQualityToken(v, ok);
                if (!ok) throw std::runtime_error("Unknown --quality value (use low, medium, or high)");
                gToolQuality = q; gHasToolQuality = true;
            } else if (a == L"--low" || a == L"/low") { gToolQuality = Quality::Low; gHasToolQuality = true; }
            else if (a == L"--medium" || a == L"/medium") { gToolQuality = Quality::Medium; gHasToolQuality = true; }
            else if (a == L"--high" || a == L"/high") { gToolQuality = Quality::High; gHasToolQuality = true; }
            else filtered.push_back(argv[i]);
        }
        argc = int(filtered.size());
        argv = filtered.data();

        if (argc >= 2 && std::wstring(argv[1]) == L"auto-bench") return autoBench(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"route") return routeStudy(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"gait") return gaitStudy(argc, argv);
        if (argc >= 2 && std::wstring(argv[1]) == L"backdrop-wait") return backdropWait();
        if (argc >= 3 && std::wstring(argv[1]) == L"bench-wipe") return benchWipe(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"transition-batch") return transitionBatch(argc, argv);
        if (argc >= 9 && std::wstring(argv[1]) == L"transition") return transitionSheet(argc, argv);
        if (argc >= 6 && std::wstring(argv[1]) == L"actors") return actors(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"study") return study(argc, argv);
        if (argc >= 8 && std::wstring(argv[1]) == L"shots") return shots(argc, argv);
        if (argc >= 6 && std::wstring(argv[1]) == L"montage") return montage(argc, argv);
        if (argc >= 4 && std::wstring(argv[1]) == L"bench") return bench(argc, argv);
        if (argc >= 2 && std::wstring(argv[1]) == L"shot") return shot(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"sheet") return sheet(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"portrait") return portrait(argv[2], argc >= 4 && std::wstring(argv[3]) == L"1" ? Style::Miniature : Style::Storybook,
                                                                                 argc >= 5 && std::wstring(argv[4]) == L"head", argc >= 5 && std::wstring(argv[4]) == L"face",
                                                                                 argc >= 5 && std::wstring(argv[4]) == L"back", argc >= 5 && std::wstring(argv[4]) == L"hands");
        if (argc >= 2 && std::wstring(argv[1]) == L"inventory") return inventory();
        if (argc >= 3 && std::wstring(argv[1]) == L"lineup") return lineup(argv[2], argc >= 4 && std::wstring(argv[3]) == L"1" ? Style::Miniature : Style::Storybook);
        printf("usage: wp-tool lineup <out.png> [0|1]\n");
        return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "error: %s\n", e.what());
        return 2;
    }
}
