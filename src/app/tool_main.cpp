// wp-tool: offline renders, contact sheets and motion studies (console).
#include "../render/renderer.hpp"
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

using namespace wp;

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

static int portrait(const std::wstring& out, Style st, bool head) {
    Gpu gpu; gpu.create(false);
    Renderer r; r.init(gpu, 1280, 600, 4);
    FrameDesc f; baseScene(f, st);
    f.lens = head ? Lens{300, 5000, 1.58f} : Lens{270, 1350, 1.05f};
    f.post.focusDist = 4.2f; f.post.focusRange = 1.2f; f.post.dofAmount = st == Style::Miniature ? 4.f : 0.f; f.post.tiltShift = .2f;
    f.shadowFocus = {0, 0, -4}; f.shadowRadius = 3;
    f.sunDir = normalize({-.5f, .55f, .7f}); f.snowfall = .15f;
    f.lights.push_back({{1.2f, 1.6f, -2.8f}, 6, {1.4f, .9f, .5f}, .1f});
    MeshData ground; ground.grid(-20, -40, 20, 2, 40, 42, [](float x, float z) { return .03f * fbm2(x * .3f, z * .3f, 3); }, [](float, float, float, V3) { return Paint{rgb(0xf4f7fb), M_SNOW}; });
    static GpuMesh gGround; gGround.upload(gpu, ground); f.add(&gGround, {});
    double t0 = now();
    auto body = buildClaudia(st, 0); auto skirt = buildClaudia(st, 1);
    printf("Claudia: %zu vertices (%.2fs)\n", body.mesh.v.size(), now() - t0);
    static GpuMesh gb, gs; gb.upload(gpu, body.mesh); gs.upload(gpu, skirt.mesh);
    const float yaws[] = {.0f, .65f, PI};
    for (int k = 0; k < 3; k++) {
        Pose p; relaxedPose(body.bind, p); float sp = head ? .36f : .75f; p.world = {-sp + k * sp, 0, -4.4f}; p.yaw = yaws[k];
        int off = int(f.bones.size()); M4 root = p.rootMatrix();
        for (int b = 0; b < kBones; b++) f.bones.push_back(root * p.bones[size_t(b)].matrix());
        Instance inst; inst.boneOffset = off; inst.variation = .3f + k * .1f;
        f.add(&gb, inst);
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
    {17, 11}, {20, 30}, {21, 31}, {22, 20}, {4, 29}, {1, 29}, {18, 21},
    {0, 1}, {0, 2}, {0, 3}, {0, 5}, {0, 6}, {0, 7}, {0, 8}, {0, 9}, {0, 10}, {0, 12}, {0, 14}, {0, 15}, {0, 16}, {0, 17}, {0, 18}, {0, 19}, {0, 20}, {0, 21}};

struct Studio {
    Gpu gpu; std::unique_ptr<Renderer> r; std::unique_ptr<Library> lib; std::unique_ptr<World> world;
    Studio(int w = 1280, int h = 600, int msaa = 4) {
        gpu.create(false); r = std::make_unique<Renderer>(); r->init(gpu, w, h, msaa);
        lib = std::make_unique<Library>(gpu); world = std::make_unique<World>(gpu, *lib);
    }
    void shot(int story, int plate, double t, uint32_t seed, Style st, const std::wstring& out, double evening = 300) {
        PostcardIn in; in.story = story; in.plate = plate; in.time = t; in.seed = seed; in.style = st; in.evening = evening; in.showKey = 7;
        FrameDesc f; world->compose(f, in);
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
    // shots <outPrefix> <story> <plate> <seed> <style> <t1> [t2 ...]: one studio, many moments.
    std::wstring prefix = argv[2]; int story = _wtoi(argv[3]), plate = _wtoi(argv[4]); uint32_t seed = uint32_t(_wtoi(argv[5]));
    Style st = _wtoi(argv[6]) ? Style::Miniature : Style::Storybook;
    Studio s;
    for (int i = 7; i < argc; i++) {
        double t = _wtof(argv[i]);
        wchar_t name[64]; swprintf(name, 64, L"_%02d_t%.1f.jpg", i - 7, t);
        s.shot(story, plate, t, seed, st, prefix + name);
    }
    printf("%d shots\n", argc - 7);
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

static int bench(int argc, wchar_t** argv) {
    // bench <story> <plate> [style] [w] [h] [msaa] [frames] [start time, s]
    int story = _wtoi(argv[2]), plate = _wtoi(argv[3]);
    Style st = argc > 4 && _wtoi(argv[4]) ? Style::Miniature : Style::Storybook;
    int w = argc > 5 ? _wtoi(argv[5]) : 1920, h = argc > 6 ? _wtoi(argv[6]) : 900, msaa = argc > 7 ? _wtoi(argv[7]) : 4, frames = argc > 8 ? _wtoi(argv[8]) : 120;
    double start = argc > 9 ? _wtof(argv[9]) : 10.0;
    Studio s(w, h, msaa);
    printf("GPU: %s, %dx%d, MSAA %d, %s\n", s.gpu.warp ? "WARP" : "hardware", w, h, msaa, styleName(st));
    PostcardIn in; in.story = story; in.plate = plate; in.seed = 12345; in.style = st; in.evening = 300; in.showKey = 7;
    double t0 = now(); s.world->prepare(in, start - 10, start + 50); printf("prepare(%.0f..%.0f s): %.2f s\n", start - 10, start + 50, now() - t0);
    ChoreoIn ci; ci.story = story; ci.plate = plate; ci.seed = 12345; ChoreoOut co;
    t0 = now(); for (int i = 0; i < 400; i++) { ci.time = i * .15; choreograph(ci, co); }
    printf("choreograph: %.3f ms/call (%zu actors)\n", (now() - t0) / 400 * 1e3, co.actors.size());
    D3D11_QUERY_DESC qd{D3D11_QUERY_EVENT, 0}; ComPtr<ID3D11Query> q; check(s.gpu.dev->CreateQuery(&qd, &q), "query");
    auto sync = [&] { s.gpu.ctx->End(q.Get()); BOOL done = FALSE; while (s.gpu.ctx->GetData(q.Get(), &done, sizeof done, 0) != S_OK) Sleep(0); };
    std::vector<double> cpu, total;
    std::map<std::string, double> passes; size_t tris = 0, draws = 0, meshes = 0;
    s.r->profiling = true;
    for (int i = 0; i < frames + 5; i++) {
        in.time = start + i / 60.0; in.frameIndex = uint32_t(i);
        double a = now(); FrameDesc f; s.world->compose(f, in); double b = now();
        s.r->render(f, 0, uint32_t(i)); sync(); double c = now();
        if (i >= 5) {
            cpu.push_back((b - a) * 1e3); total.push_back((c - a) * 1e3);
            for (auto& [n, ms] : s.r->timings) passes[n] += ms / frames;
        }
        if (i == 0) {
            std::set<const GpuMesh*> u; draws = f.draws.size();
            for (auto& d : f.draws) { tris += d.mesh->count / 3; u.insert(d.mesh); }
            meshes = u.size();
        }
    }
    printf("draw items %zu, unique meshes %zu, triangles %.2f M\n", draws, meshes, tris / 1e6);
    for (auto& [n, ms] : passes) printf("  %-15s %6.2f ms\n", n.c_str(), ms);
    std::sort(total.begin(), total.end());
    double avgCpu = 0; for (double v : cpu) avgCpu += v; avgCpu /= cpu.size();
    double avg = 0; for (double v : total) avg += v; avg /= total.size();
    printf("compose %.2f ms; frame (compose+render+GPU) avg %.2f ms, median %.2f, p95 %.2f  => %.1f fps single, %.1f fps during fades\n",
           avgCpu, avg, total[total.size() / 2], total[total.size() * 95 / 100], 1000 / avg, 1000 / (2 * avg));
    return 0;
}

// montage <out.jpg> <cols> <thumbW> <dir|files...>: labelled contact sheet (GDI halftone scaling).
static int montage(int argc, wchar_t** argv) {
    std::wstring out = argv[2]; int cols = std::max(1, _wtoi(argv[3])), tw = std::max(64, _wtoi(argv[4]));
    std::vector<std::wstring> files;
    for (int i = 5; i < argc; i++) {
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
    int th = tw * 600 / 1280, rows = int((files.size() + size_t(cols) - 1) / size_t(cols)), W = cols * tw, H = rows * th;
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr; HDC dc = CreateCompatibleDC(nullptr); HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, bmp); SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr);
    HFONT font = CreateFontW(-std::max(11, tw / 28), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    SelectObject(dc, font); SetBkMode(dc, OPAQUE); SetBkColor(dc, RGB(0, 0, 0)); SetTextColor(dc, RGB(255, 240, 200));
    for (size_t i = 0; i < files.size(); i++) {
        int w, h; std::vector<uint8_t> px;
        if (!readImage(files[i], w, h, px)) continue;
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

static int study(int argc, wchar_t** argv) {
    // study <out.md> : measured motion/set checks for every postcard of the deck (ground contact for now)
    std::wstring out = argv[2];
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

    // Spacing and planted feet: 60 s at 30 Hz (seed 11) per story/plate pair.
    fprintf(f, "\n## Spacing and planted feet\n\nEach story/plate pair is sampled for 60 s at 30 Hz (seed 11, background life on).\n"
               "*Clearance* is the closest approach between two ground-level actors' footprints (people r = 0.22 m x scale,\n"
               "animals r = 0.45 m x scale; negative = footprints overlap). *Slip* is how far a person's sole moves between\n"
               "frames while it stays planted (sole < 6 mm in both frames; moves over 0.3 m are re-entries and are skipped);\n"
               "skating cards glide by design and are not measured.\n"
               "*Lowest sole* is the lowest any person's sole goes (below 0 = into the floor; parts parked more than 1 m below\n"
               "the floor to hide them are ignored; where it is below -2 cm the time and actor (group x 1000 + model) are given).\n"
               "Overlays sharing their owner's pose are not counted as neighbours.\n\n"
               "| Story | Plate | Actors | Clearance | Feet | Slip p99 | Slip max | Lowest sole |\n|---|---|---|---|---|---|---|---|\n");
    std::set<int> seen;
    for (auto c : kDeck) {
        if (!seen.insert(c.story * 100 + c.plate).second) continue;
        bool skating = c.story == 15 || c.story == 20 || c.story == 22;
        ChoreoOut co; std::map<uint64_t, std::pair<V3, V3>> prev; std::vector<float> slips;
        float clear = 1e9f, low = 1e9f, lowAt = 0; int lowWho = 0; size_t most = 0;
        for (int fr = 0; fr < 1800; fr++) {
            ChoreoIn ci; ci.story = c.story; ci.plate = c.plate; ci.time = fr / 30.0; ci.seed = 11; choreograph(ci, co);
            struct Foot { V3 p; float r; }; std::vector<Foot> ground;
            std::map<uint64_t, std::pair<V3, V3>> now_;
            for (auto& a : co.actors) {
                if (a.opacity <= .01f || std::fabs(a.world.y) > .4f || isParticleActor(a.group, a.model) || a.group == ActorGroup::Ladder || a.group == ActorGroup::Tree) continue;
                if (a.group == ActorGroup::Workshop && a.model >= 2) continue;  // the elves' ladder and ornaments (an elf bind, not a person)
                bool animal = a.group == ActorGroup::Wildlife;
                ground.push_back({a.world, (animal ? .45f : .22f) * a.scale});
                if (animal) continue;
                const auto& b = bindOf(a.group, a.model);
                if (std::fabs(b[17].y) > .05f || std::fabs(b[18].y) > .05f) continue;  // not a human rig
                V3 L = a.point(b[17], 5), R = a.point(b[18], 11);
                if (std::min(L.y, R.y) > -1 && std::min(L.y, R.y) < low) { low = std::min(L.y, R.y); lowAt = float(ci.time); lowWho = int(a.group) * 1000 + int(a.model); }
                uint64_t key = (uint64_t(a.group) << 40) | (uint64_t(a.model) << 20) | a.member;
                now_[key] = {L, R};
                auto it = prev.find(key);
                if (!skating && it != prev.end()) {
                    auto planted = [&](V3 p, V3 q) { float m = dist2D(p, q); if (p.y < .006f && q.y < .006f && m < .3f) slips.push_back(m); };
                    planted(L, it->second.first); planted(R, it->second.second);
                }
            }
            prev.swap(now_); most = std::max(most, ground.size());
            for (size_t i = 0; i < ground.size(); i++) for (size_t j = i + 1; j < ground.size(); j++) {
                float dd = dist2D(ground[i].p, ground[j].p);
                if (dd < .02f) continue;  // overlays (garments, carried props) share their owner's pose
                clear = std::min(clear, dd - ground[i].r - ground[j].r);
            }
        }
        std::sort(slips.begin(), slips.end());
        char cl[32], s99[32], smax[32], lo[64];
        if (most > 1) snprintf(cl, 32, "%.2f m", clear); else snprintf(cl, 32, "-");
        if (!slips.empty()) { snprintf(s99, 32, "%.1f mm", slips[slips.size() * 99 / 100] * 1000); snprintf(smax, 32, "%.1f mm", slips.back() * 1000); }
        else { snprintf(s99, 32, skating ? "glide" : "-"); snprintf(smax, 32, skating ? "glide" : "-"); }
        if (low < 1e8f) snprintf(lo, 64, low < -.02f ? "%.1f cm (t %.1f, %d)" : "%.1f cm", low * 100, lowAt, lowWho); else snprintf(lo, 64, "-");
        fprintf(f, "| %d | %d | %zu | %s | %zu | %s | %s | %s |\n", c.story, c.plate, most, cl, slips.size(), s99, smax, lo);
        printf("motion story %2d plate %2d done\n", c.story, c.plate); fflush(stdout);
    }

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

    // Set obstacles: how far a ground-level actor's footprint reaches into a trunk, a bough skirt or a building / prop.
    fprintf(f, "\n## Set obstacles\n\nEach postcard is sampled over 200 s at 2 Hz for 4 seeds (with the bear / Yeti calls where the plate takes\n"
               "them). Footprints are as in *Spacing* (people r = 0.22 m x scale, animals 0.45 m x scale). The obstacles are\n"
               "the set's spruces (trunk r = 3.5 %% of the height, bough skirt r = 30 %%) and every other placed piece where\n"
               "its triangles reach into the 0.15-1.5 m band (walls, boards, fences, props; 10 cm cells). *Depth* is the\n"
               "deepest a footprint reaches into one (negative = the closest it stays clear); *> 5 cm* counts actor samples\n"
               "deeper than that. *Worst at* gives the tree (trunk / boughs) or the actor's position (solid).\n\n"
               "| Card | Story | Plate | Trees | Trunk | Boughs | Solid | > 5 cm | Worst at |\n|---|---|---|---|---|---|---|---|---|\n");
    {
        int card = 0; ChoreoOut co;
        const char* kindName[] = {"trunk", "boughs", "solid"};
        for (auto c : kDeck) {
            const SetData& d = s.world->set(c.plate, c.story, Style::Storybook);
            // Bucket the obstacles on a 2 m grid over the walking area.
            const float gx0 = -70, gz0 = -150, gc = 2; const int gnx = 70, gnz = 78;
            std::vector<std::vector<int>> grid(size_t(gnx) * gnz);
            for (size_t o = 0; o < d.obstacles.size(); o++) {
                const auto& ob = d.obstacles[o]; float rr = ob.r + 1;
                int i0 = std::max(0, int((ob.c.x - rr - gx0) / gc)), i1 = std::min(gnx - 1, int((ob.c.x + rr - gx0) / gc));
                int j0 = std::max(0, int((ob.c.z - rr - gz0) / gc)), j1 = std::min(gnz - 1, int((ob.c.z + rr - gz0) / gc));
                for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) grid[size_t(j) * gnx + size_t(i)].push_back(int(o));
            }
            float deep[3] = {-1e9f, -1e9f, -1e9f}, worstAll = -1e9f; int over = 0; char where[128] = "-"; V3 deepAt[3];
            const bool calls = c.plate == 2 || c.plate == 4 || c.plate == 26 || c.plate == 29 || c.plate == 23;
            for (uint32_t seed = 1; seed <= 4; seed++) for (int call = 0; call < (calls ? 3 : 1); call++) for (double t = 0; t < 200; t += .5) {
                ChoreoIn ci; ci.story = c.story; ci.plate = c.plate; ci.time = t; ci.seed = seed * 2654435761u;
                ci.bearStart = call == 1 ? 0 : -1; ci.yetiStart = call == 2 ? 0 : -1;
                choreograph(ci, co);
                for (auto& a : co.actors) {
                    if (a.opacity <= .01f || std::fabs(a.world.y) > .25f || isParticleActor(a.group, a.model) || a.group == ActorGroup::Ladder || a.group == ActorGroup::Tree) continue;
                    if (a.group == ActorGroup::Workshop && a.model >= 2) continue;  // the elves' ladder and ornaments
                    if (a.group == ActorGroup::Village && !((a.model >= 26 && a.model <= 29) || a.model >= 34)) continue;  // vehicles, harness, signs, props
                    int gi = int((a.world.x - gx0) / gc), gj = int((a.world.z - gz0) / gc);
                    if (gi < 0 || gj < 0 || gi >= gnx || gj >= gnz) continue;
                    float ra = (a.group == ActorGroup::Wildlife ? .45f : .22f) * a.scale, deepest = -1e9f;
                    auto note = [&](int kind, float pen, V3 at) {
                        if (pen > deep[kind]) { deep[kind] = pen; deepAt[kind] = at; }
                        deepest = std::max(deepest, pen);
                        if (pen > worstAll) {
                            worstAll = pen;
                            snprintf(where, sizeof where, "%s (%.1f, %.1f), t %.1f, seed %u%s, actor %d", kindName[kind], at.x, at.z, t, seed, call == 1 ? " bears" : call == 2 ? " yeti" : "", int(a.group) * 1000 + int(a.model));
                        }
                    };
                    for (int o : grid[size_t(gj) * gnx + size_t(gi)]) {
                        const auto& ob = d.obstacles[size_t(o)];
                        note(ob.kind, ra + ob.r - dist2D(a.world, ob.c), ob.c);
                    }
                    if (d.solids) note(2, ra - std::max(0.f, d.solids->at(a.world.x, a.world.z) - SolidField::cell * .5f), a.world);
                    if (deepest > .05f) over++;
                }
            }
            auto cm = [&](int k) {
                char b[48]; float v = deep[k];
                if (v < -1e8f) snprintf(b, sizeof b, "-"); else if (v > .05f) snprintf(b, sizeof b, "%.0f cm (%.1f, %.1f)", v * 100, deepAt[k].x, deepAt[k].z); else snprintf(b, sizeof b, "%.0f cm", v * 100);
                return std::string(b);
            };
            fprintf(f, "| %d | %d | %d | %zu | %s | %s | %s | %d | %s |\n", card, c.story, c.plate, d.obstacles.size() / 2, cm(0).c_str(), cm(1).c_str(), cm(2).c_str(),
                    over, worstAll > 0 ? where : "-");
            printf("obstacles card %2d done\n", card); fflush(stdout);
            card++;
        }
    }
    fclose(f);
    return 0;
}

// actors <story> <plate> <seed> <time>: every actor the choreography emits (and the elf trees), for diagnosis.
static int actors(int argc, wchar_t** argv) {
    ChoreoIn ci; ci.story = _wtoi(argv[2]); ci.plate = _wtoi(argv[3]); ci.seed = uint32_t(_wtoi(argv[4])); ci.time = _wtof(argv[5]);
    ChoreoOut co; choreograph(ci, co);
    const char* gn[] = {"Wildlife", "Village", "Cast", "Workshop", "Rink", "Ladder", "Tree"};
    printf("story %d plate %d seed %u t %.2f: %zu actors, guest %d\n", ci.story, ci.plate, ci.seed, ci.time, co.actors.size(), co.guest);
    for (auto& a : co.actors) {
        V3 p = co.lens.project(a.world);
        printf("  %-8s %3u #%u  world (%7.2f, %5.2f, %7.2f)  px (%6.0f, %5.0f)  scale %.2f  yaw %5.2f  opacity %.2f\n", gn[int(a.group)], a.model, a.member,
               a.world.x, a.world.y, a.world.z, p.x, p.y, a.scale, a.yaw, a.opacity);
    }
    for (auto& t : co.elfTrees) printf("  elf tree (%.2f, %.2f, %.2f) scale %.2f clock %.2f lamps %d moving %zu\n", t.pos.x, t.pos.y, t.pos.z, t.scale, t.clock, elfLampsLit(t.clock), t.moving.size());
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc >= 6 && std::wstring(argv[1]) == L"actors") return actors(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"study") return study(argc, argv);
        if (argc >= 8 && std::wstring(argv[1]) == L"shots") return shots(argc, argv);
        if (argc >= 6 && std::wstring(argv[1]) == L"montage") return montage(argc, argv);
        if (argc >= 4 && std::wstring(argv[1]) == L"bench") return bench(argc, argv);
        if (argc >= 2 && std::wstring(argv[1]) == L"shot") return shot(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"sheet") return sheet(argc, argv);
        if (argc >= 3 && std::wstring(argv[1]) == L"portrait") return portrait(argv[2], argc >= 4 && std::wstring(argv[3]) == L"1" ? Style::Miniature : Style::Storybook, argc >= 5 && std::wstring(argv[4]) == L"head");
        if (argc >= 2 && std::wstring(argv[1]) == L"inventory") return inventory();
        if (argc >= 3 && std::wstring(argv[1]) == L"lineup") return lineup(argv[2], argc >= 4 && std::wstring(argv[3]) == L"1" ? Style::Miniature : Style::Storybook);
        printf("usage: wp-tool lineup <out.png> [0|1]\n");
        return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "error: %s\n", e.what());
        return 2;
    }
}
