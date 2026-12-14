// Winter Postcards 2 player: window modes, the journey show clock, keyboard controls and the
// live switch between the two art styles (S). Modes and keys mirror the 1.4.5 player.
#include "player.hpp"
#include "../core/image.hpp"
#include "../show/help.hpp"
#include <d3d11_4.h>
#include <dxgi1_3.h>
#include <shellapi.h>
#include <shlobj.h>
#include <chrono>
#include <cwchar>
#include <memory>

using namespace wp;

namespace {
using Clock = std::chrono::steady_clock;
constexpr wchar_t kCaption[] = L"Winter Postcards 2";
constexpr double kCardSeconds = 60;  // the help card and the quit question close by themselves after a minute without keys

std::wstring widen(const char* s) { std::wstring w; while (*s) w += wchar_t(*s++); return w; }

// The /c box: the version and the same key list as the H card.
std::wstring aboutText() {
    std::wstring t = L"Winter Postcards 2 (" + widen(help::kVersion) + L")\n\n"
        L"A 3D re-creation of Winter Postcards 1.4.5 (github.com/BigSamYork/Winter-Postcards, MIT) in two art styles: "
        L"Storybook 3D and Stop-Motion Miniature. The original choreography drives every character.\n\n";
    for (auto& k : help::kKeys) t += widen(k.keys) + L": " + widen(k.what) + L"\n";
    t += L"\nCommand line: /w window, /garage, /s screen saver, /c about, /p <hwnd> preview,\n"
         L"/storybook or /miniature (start style), /low /medium /high /auto (graphics), /seed <n>, /card <story> <plate>.";
    return t;
}

enum class Mode { Show, Window, Saver, Preview, Config };
constexpr int kLevels = 5;
constexpr float kScalesLow[kLevels]  = {.68f, .58f, .50f, .42f, .35f};
constexpr float kScalesMed[kLevels]  = {1.f,  .85f, .72f, .60f, .50f};
constexpr float kScalesHigh[kLevels] = {1.f,  .90f, .80f, .72f, .65f};
const float* scalesFor(Quality q) {
    return q == Quality::Low ? kScalesLow : (q == Quality::High ? kScalesHigh : kScalesMed);
}

// A different route each run. The shuffle needs variety, not secrecy, so the clocks and ids are mixed.
uint32_t routeSeed() {
    LARGE_INTEGER qpc{}; QueryPerformanceCounter(&qpc);
    FILETIME ft{}; GetSystemTimeAsFileTime(&ft);
    uint32_t h = hashCombine(uint32_t(qpc.QuadPart), uint32_t(qpc.QuadPart >> 32));
    h = hashCombine(h, ft.dwLowDateTime);
    h = hashCombine(h, ft.dwHighDateTime);
    h = hashCombine(h, GetCurrentProcessId());
    h = hashCombine(h, GetCurrentThreadId());
    return hashCombine(h, uint32_t(reinterpret_cast<uintptr_t>(&qpc) >> 4));
}

struct Options {
    Mode mode = Mode::Show; bool garage = false; HWND parent = nullptr;
    int style = -1, quality = -1; bool seeded = false; uint32_t seed = 0; int cardStory = -1, cardPlate = 0;
};

class App {
public:
    explicit App(const Options& o) : opt(o), mode(o.mode), garage(o.garage) {}
    bool done = false;

    void create(HINSTANCE inst) {
        WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"WinterPostcards2.Player";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
        wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
        if (!wc.hIcon) wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
        if (!wc.hIconSm) wc.hIconSm = wc.hIcon;
        if (!RegisterClassExW(&wc)) throw std::runtime_error("Cannot register the player window");
        RECT r{}; DWORD winStyle = WS_POPUP, ex = 0;
        if (mode == Mode::Preview) { winStyle = WS_CHILD; GetClientRect(opt.parent, &r); }
        else if (mode == Mode::Window) { winStyle = WS_OVERLAPPEDWINDOW; r = windowedRect(); }
        else { r = monitorRect(nullptr); ex = WS_EX_TOPMOST; fullscreen = true; }
        self = this;
        hwnd = CreateWindowExW(ex, wc.lpszClassName, kCaption, winStyle, r.left, r.top, r.right - r.left, r.bottom - r.top, opt.parent, nullptr, inst, nullptr);
        if (!hwnd) throw std::runtime_error("Cannot create the player window");

        gpu.create(false);
        renderer = std::make_unique<Renderer>();
        renderer->init(gpu, 1280, 600, 4);
        lib = std::make_unique<Library>(gpu);
        world = std::make_unique<World>(gpu, *lib);
        prep = std::make_unique<Preparer>(*world);
        timer.init(gpu.dev.Get());
        createSwapChain();
        overlay.init(); overlay.attach(swap.Get());

        uint32_t seed = opt.seeded ? opt.seed : routeSeed();
        trackSeen = !opt.seeded && opt.cardStory < 0 && mode != Mode::Preview;
        shownMask = trackSeen ? loadSeenScenes() : 0;
        clock = std::make_unique<JourneyClock>(seed, shownMask);
        clock->settingSeconds = loadHold();
        if (opt.cardStory >= 0) clock->force(Story(opt.cardStory), opt.cardPlate, shuffleKey(seed ^ 0x51ed27u));
        style = opt.style >= 0 ? Style(opt.style) : loadStyle();
        targetStyle = style;

        HDC dc = GetDC(hwnd); int hz = GetDeviceCaps(dc, VREFRESH); ReleaseDC(hwnd, dc);
        budgetMs = 1000.0 / std::clamp(hz > 1 ? hz : 60, 30, 60) * .85;

        if (mode == Mode::Preview) {
            applyQuality(Quality::Low, false, 0.0, false);
            benchDone = true;
        } else if (opt.quality >= 0) {
            applyQuality(Quality(opt.quality), false, 0.0, false);
            benchDone = true;
        } else if (gpu.softwareAdapter) {
            applyQuality(Quality::Low, true, 999.0, false);
            benchDone = true;
        }

        ShowWindow(hwnd, SW_SHOW);
        if (mode != Mode::Preview) SetForegroundWindow(hwnd);
        GetCursorPos(&mouse0); start = last = Clock::now();
        if (fullscreen && mode == Mode::Show) SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    }

    void run() {
        MSG msg{};
        while (!done) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) done = true;
                TranslateMessage(&msg); DispatchMessageW(&msg);
            }
            if (done) break;
            if (IsIconic(hwnd)) { WaitMessage(); last = Clock::now(); continue; }
            auto t = Clock::now();
            double dt = std::min(std::chrono::duration<double>(t - last).count(), .25);
            last = t;
            frame(dt);
            if (paused && !overlayAnimating()) MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
        }
        if (fullscreen && mode == Mode::Show) SetThreadExecutionState(ES_CONTINUOUS);
        ShowWindow(hwnd, SW_HIDE);
    }

private:
    static inline App* self = nullptr;
    Options opt; Mode mode; bool garage, fullscreen = false, paused = false, resized = false;
    int helpPage = 0;       // 0 closed, 1 keys, 2 revision history
    bool quitAsk = false;   // "Are you sure you want to quit?" (Esc), shown with the help card
    HWND hwnd = nullptr; RECT restoreRect{};
    Gpu gpu; std::unique_ptr<Renderer> renderer; std::unique_ptr<Library> lib; std::unique_ptr<World> world; std::unique_ptr<Preparer> prep;
    ComPtr<IDXGISwapChain1> swap; ComPtr<ID3D11RenderTargetView> backRTV; int backW = 0, backH = 0;
    Overlay overlay; GpuTimer timer;
    std::unique_ptr<JourneyClock> clock;
    Style style = Style::Storybook, targetStyle = Style::Storybook, fromStyle = Style::Storybook;
    Quality quality = Quality::Medium, targetQuality = Quality::Medium;
    bool benchDone = false, benchSplashShown = false, autoSelected = false, announceAutoOnStart = false;
    bool trackSeen = false; uint64_t shownMask = 0; uint32_t lastRecordedVisit = ~0u;
    double autoBenchMs = 0.0;
    double styleFade = -1;  // seconds into a style dissolve, <0 none
    bool started = false, pendingCue = false, pendingCut = false, snapRequested = false;
    std::string plannedKeys; std::wstring titleShown;
    std::wstring label; Clock::time_point labelAt{}, helpAt{}, cardAt{}, start{}, last{};
    POINT mouse0{}; uint32_t frameIndex = 0;
    int level = 0; double budgetMs = 14, cardMs = -1, overSince = -1, underSince = -1;
    bool showStats = false; double fps = 0, gpuCardMs = 0;

    // ------------------------------------------------------------ window helpers
    static RECT windowedRect() { RECT r{60, 60, 1060, 529}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); return r; }
    static RECT monitorRect(HWND w) {
        MONITORINFO mi{sizeof mi}; HMONITOR mon;
        if (w) mon = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST);
        else { POINT pt{}; GetCursorPos(&pt); mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY); }
        if (!GetMonitorInfoW(mon, &mi)) throw std::runtime_error("Cannot locate the display");
        return mi.rcMonitor;
    }
    void setFullscreen(bool on) {
        if (on == fullscreen || mode == Mode::Preview || mode == Mode::Saver) return;
        if (on) {
            GetWindowRect(hwnd, &restoreRect);
            RECT r = monitorRect(hwnd);
            SetWindowLongPtrW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(hwnd, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
        } else {
            RECT r = restoreRect.right > restoreRect.left ? restoreRect : windowedRect();
            SetWindowLongPtrW(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
            SetWindowPos(hwnd, HWND_NOTOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            SetThreadExecutionState(ES_CONTINUOUS);
            titleShown.clear();
        }
        fullscreen = on; resized = true;
    }

    // ------------------------------------------------------------ swap chain
    void createSwapChain() {
        ComPtr<IDXGIDevice> dxdev; check(gpu.dev.As(&dxdev), "IDXGIDevice");
        ComPtr<IDXGIAdapter> adapter; check(dxdev->GetAdapter(&adapter), "adapter");
        ComPtr<IDXGIFactory2> factory; check(adapter->GetParent(IID_PPV_ARGS(&factory)), "DXGI factory");
        DXGI_SWAP_CHAIN_DESC1 d{}; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        d.Scaling = DXGI_SCALING_STRETCH; d.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        if (FAILED(factory->CreateSwapChainForHwnd(gpu.dev.Get(), hwnd, &d, nullptr, nullptr, &swap))) {
            d.Flags = 0;
            if (FAILED(factory->CreateSwapChainForHwnd(gpu.dev.Get(), hwnd, &d, nullptr, nullptr, &swap))) {
                d.BufferCount = 1; d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
                check(factory->CreateSwapChainForHwnd(gpu.dev.Get(), hwnd, &d, nullptr, nullptr, &swap), "swap chain");
            }
        }
        ComPtr<IDXGISwapChain2> swap2;
        if (SUCCEEDED(swap.As(&swap2))) swap2->SetMaximumFrameLatency(1);
        ComPtr<IDXGIDevice1> dxdev1;
        if (SUCCEEDED(gpu.dev.As(&dxdev1))) dxdev1->SetMaximumFrameLatency(1);
        factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        bindBackBuffer();
    }
    void bindBackBuffer() {
        ComPtr<ID3D11Texture2D> bb; check(swap->GetBuffer(0, IID_PPV_ARGS(&bb)), "back buffer");
        check(gpu.dev->CreateRenderTargetView(bb.Get(), nullptr, &backRTV), "back buffer view");
        D3D11_TEXTURE2D_DESC td{}; bb->GetDesc(&td); backW = int(td.Width); backH = int(td.Height);
    }
    void resizeSwapChain() {
        RECT rc{}; GetClientRect(hwnd, &rc);
        if (rc.right <= 0 || rc.bottom <= 0) return;  // minimized: wait for a non-zero client area
        int w = int(rc.right), h = int(rc.bottom);
        if (w == backW && h == backH) return;
        overlay.detach(); backRTV.Reset(); gpu.ctx->ClearState(); gpu.ctx->Flush();
        check(swap->ResizeBuffers(0, UINT(w), UINT(h), DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers");
        bindBackBuffer(); overlay.attach(swap.Get());
    }

    // The 1280:600 picture inside the client area (garage framing leaves 200/800 black on top).
    D2D1_RECT_F pictureRect() const {
        float g = garage ? 800.f : 600.f, s = std::min(backW / 1280.f, backH / g);
        float w = 1280 * s, h = 600 * s, x = (backW - w) * .5f, y = (backH - g * s) * .5f + (garage ? 200 * s : 0);
        return {std::floor(x), std::floor(y), std::floor(x) + std::floor(w), std::floor(y) + std::floor(h)};
    }
    void fitRenderer(const D2D1_RECT_F& pic) {
        int w, h;
        if (mode == Mode::Preview) { w = 640; h = 300; }
        else {
            float s = scalesFor(quality)[level];
            int minW = quality == Quality::Low ? 448 : 640;
            w = std::clamp(int((pic.right - pic.left) * s) & ~1, minW, 3840);
            h = int(std::lround(w * 600.0 / 1280.0));
        }
        if (w != renderer->width() || h != renderer->height()) renderer->resize(w, h);
    }

    void applyQuality(Quality q, bool isAuto, double measuredMs, bool notify) {
        quality = targetQuality = q;
        autoSelected = isAuto;
        autoBenchMs = measuredMs;
        level = (q == Quality::Low && gpu.softwareAdapter) ? 2 : 0;
        overSince = underSince = cardMs = -1;
        outgoingFrozen = false;
        plannedKeys.clear();
        renderer->setQuality(q);
        titleShown.clear();
        last = Clock::now();
        if (notify) {
            say(L"Graphics: " + widen(qualityName(q)));
        } else if (isAuto) {
            announceAutoOnStart = true;
        }
    }

    // Quick offscreen hardware test on Ribbon Rink (Story::Rink = 15, Plate 13) at canonical 1280x600 Medium settings:
    //   <= 11.0 ms (>= 90 fps) -> High fidelity
    //   11.0..41.67 ms (24..90 fps) -> Medium fidelity
    //   > 41.67 ms (< 24 fps) -> Low fidelity
    void runStartupBenchmark() {
        if (gpu.softwareAdapter) {
            applyQuality(Quality::Low, true, 999.0, false);
            benchDone = true;
            return;
        }
        renderer->setQuality(Quality::Medium);
        if (renderer->width() != 1280 || renderer->height() != 600) renderer->resize(1280, 600);

        auto* d = gpu.dev.Get();
        auto* c = gpu.ctx.Get();
        ComPtr<ID3D11Device5> d5; ComPtr<ID3D11DeviceContext4> c4; ComPtr<ID3D11Fence> fence;
        HANDLE fenceEv = nullptr; UINT64 fenceVal = 0;
        if (SUCCEEDED(gpu.dev.As(&d5)) && SUCCEEDED(gpu.ctx.As(&c4)) && SUCCEEDED(d5->CreateFence(0, D3D11_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence))))
            fenceEv = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        ComPtr<ID3D11Query> qEv, qDj, qA, qB;
        if (!fenceEv) { D3D11_QUERY_DESC qd{D3D11_QUERY_EVENT, 0}; d->CreateQuery(&qd, &qEv); }
        { D3D11_QUERY_DESC qd{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; d->CreateQuery(&qd, &qDj); }
        { D3D11_QUERY_DESC qd{D3D11_QUERY_TIMESTAMP, 0}; d->CreateQuery(&qd, &qA); d->CreateQuery(&qd, &qB); }

        auto waitGpu = [&]() {
            if (fenceEv) {
                c4->Signal(fence.Get(), ++fenceVal);
                fence->SetEventOnCompletion(fenceVal, fenceEv);
                c4->Flush();
                WaitForSingleObject(fenceEv, 2000);
            } else if (qEv) {
                c->End(qEv.Get()); c->Flush();
                BOOL ok = FALSE;
                while (c->GetData(qEv.Get(), &ok, sizeof ok, 0) != S_OK) Sleep(0);
            }
        };

        PostcardIn bin; bin.story = int(Story::Rink); bin.plate = 13; bin.time = 10.0; bin.seed = 12345u;
        bin.evening = 300.0; bin.showKey = 7u; bin.style = Style::Storybook; bin.quality = Quality::Medium;
        TransitionParams btr; btr.id = -1; btr.progress = 0.f; btr.style = Style::Storybook; btr.quality = Quality::Medium;

        // Warm up set, skaters, shader driver state, and GPU clocks (3 frames, with very-slow-hardware early exit).
        bool slowEarlyOut = false;
        for (int w = 0; w < 3; ++w) {
            bin.time = 10.0 + w / 60.0; bin.frameIndex = uint32_t(w);
            auto tw0 = Clock::now();
            FrameDesc bf; world->compose(bf, bin);
            renderer->render(bf, 0, uint32_t(w));
            renderer->presentOffscreen(btr);
            waitGpu();
            double wms = std::chrono::duration<double, std::milli>(Clock::now() - tw0).count();
            if (w == 2 && wms > 160.0) { slowEarlyOut = true; break; }
        }

        double medMs = 90.0;
        if (!slowEarlyOut) {
            std::vector<double> samplesMs;
            auto loopStart = Clock::now();
            for (int k = 0; k < 8; ++k) {
                bin.time = 10.1 + k / 60.0; bin.frameIndex = uint32_t(10 + k);
                FrameDesc bf; world->compose(bf, bin);
                auto t0 = Clock::now();
                if (qDj && qA && qB) { c->Begin(qDj.Get()); c->End(qA.Get()); }
                renderer->render(bf, 0, uint32_t(10 + k));
                renderer->presentOffscreen(btr);
                if (qDj && qA && qB) { c->End(qB.Get()); c->End(qDj.Get()); }
                waitGpu();
                double wallMs = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
                double gpuMs = wallMs;
                if (qDj && qA && qB) {
                    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{}; UINT64 a = 0, b = 0;
                    if (c->GetData(qDj.Get(), &dj, sizeof dj, 0) == S_OK && !dj.Disjoint && dj.Frequency > 0 &&
                        c->GetData(qA.Get(), &a, sizeof a, 0) == S_OK && c->GetData(qB.Get(), &b, sizeof b, 0) == S_OK && b >= a) {
                        gpuMs = double(b - a) * 1e3 / double(dj.Frequency);
                    }
                }
                samplesMs.push_back(gpuMs);
                if (std::chrono::duration<double>(Clock::now() - loopStart).count() > 0.65 && samplesMs.size() >= 4) break;
            }
            if (!samplesMs.empty()) {
                // Use the settled second half if >= 4 frames so transient driver JIT on early frames never misclassifies.
                size_t startIdx = samplesMs.size() >= 4 ? samplesMs.size() / 2 : 0;
                std::vector<double> settled(samplesMs.begin() + ptrdiff_t(startIdx), samplesMs.end());
                std::sort(settled.begin(), settled.end());
                medMs = settled[settled.size() / 2];
            }
        }
        if (fenceEv) CloseHandle(fenceEv);

        constexpr double kLowCutoffMs = 1000.0 / 24.0; // ~41.67 ms: only switch to Low when hardware cannot sustain >= 24 fps
        Quality chosen = medMs <= 11.0 ? Quality::High : (medMs <= kLowCutoffMs ? Quality::Medium : Quality::Low);
        renderer->warmQualityShaders();
        applyQuality(chosen, true, medMs, false);
        benchDone = true;
    }

    // ------------------------------------------------------------ show
    static std::string cardKey(const Playing& p, Style s, Quality q) {
        int meshTier = int(q);
        return std::to_string(int(p.card.story)) + "/" + std::to_string(p.card.plate) + "/" + std::to_string(p.card.seed)
             + "/" + std::to_string(int(s)) + "/m" + std::to_string(meshTier);
    }
    PostcardIn postcard(const Playing& p, Style s, Quality q) const {
        PostcardIn in; in.story = int(p.card.story); in.plate = p.card.plate; in.time = p.clock; in.seed = p.card.seed;
        in.bearStart = p.bearStart; in.yetiStart = p.yetiStart; in.evening = clock->weather; in.showKey = clock->key;
        in.style = s; in.quality = q; in.frameIndex = frameIndex;
        return in;
    }
    PostcardIn postcard(const Playing& p, Style s) const { return postcard(p, s, quality); }
    PrepJob job(const Playing& p, Style s, Quality q) const {
        PrepJob j; j.key = cardKey(p, s, q); j.in = postcard(p, s, q); j.from = p.clock;
        j.to = p.card.story == Story::Elves ? std::max(p.clock, kElfFarewell) + 5 : p.clock + 135;
        return j;
    }
    PrepJob job(const Playing& p, Style s) const { return job(p, s, targetQuality); }
    static std::string wipeKey(const FadePlan& fp, Style s) {
        return "wipe/" + std::to_string(int(fp.id)) + "/" + std::to_string(fp.seed) + "/" + std::to_string(int(s));
    }
    PrepJob wipeJob(const FadePlan& fp, Style s) const {
        PrepJob j; j.key = wipeKey(fp, s); j.in.style = s; j.isWipe = true; j.wipeId = fp.id; j.wipeSeed = fp.seed;
        return j;
    }
    struct NextCue { Playing incoming; FadePlan fade; };
    NextCue peekNext() const {
        JourneyClock c = *clock;
        if (c.fading) c.finish();
        c.cue();
        return {c.incoming, c.fade};
    }
    // Keeps the preparer working on what the show needs next, in priority order.
    void plan(const NextCue& next) {
        std::vector<PrepJob> jobs;
        Style other = style == Style::Storybook ? Style::Miniature : Style::Storybook;
        jobs.push_back(job(clock->now, targetStyle));
        if (clock->fading) {
            jobs.push_back(job(clock->incoming, targetStyle));
            if (isActorWipe(clock->fade.id)) jobs.push_back(wipeJob(clock->fade, targetStyle));
        }
        jobs.push_back(job(next.incoming, targetStyle));
        if (isActorWipe(next.fade.id)) jobs.push_back(wipeJob(next.fade, targetStyle));
        if (targetStyle != style) { jobs.push_back(job(clock->now, style)); jobs.push_back(job(next.incoming, style)); }
        else if (mode != Mode::Preview) {
            jobs.push_back(job(clock->now, other));
            if (clock->fading) {
                jobs.push_back(job(clock->incoming, other));
                if (isActorWipe(clock->fade.id)) jobs.push_back(wipeJob(clock->fade, other));
            }
            jobs.push_back(job(next.incoming, other));
            if (isActorWipe(next.fade.id)) jobs.push_back(wipeJob(next.fade, other));
        }
        std::string keys; for (auto& j : jobs) keys += j.key + ";";
        if (keys != plannedKeys) { prep->want(jobs); plannedKeys = keys; }
    }
    bool cardReady(const Playing& p, Style s, Quality q) { return prep->ready(cardKey(p, s, q)); }
    bool cardReady(const Playing& p, Style s) { return cardReady(p, s, quality); }
    bool wipeReady(const FadePlan& fp, Style s) { return !isActorWipe(fp.id) || prep->ready(wipeKey(fp, s)); }

    void recordCurrentScene() {
        if (!trackSeen || !clock) return;
        const auto& all = deckCards();
        uint64_t full = all.size() >= 64 ? ~uint64_t(0) : ((uint64_t(1) << all.size()) - 1u);
        shownMask &= full;
        for (size_t i = 0; i < all.size(); ++i) {
            if (all[i].story == clock->now.card.story && all[i].plate == clock->now.card.plate) {
                shownMask |= (uint64_t(1) << i);
                if ((shownMask & full) == full) shownMask = (uint64_t(1) << i);
                saveSeenScenes(shownMask);
                break;
            }
        }
    }

    void update(double dt) {
        if (!benchDone) {
            if (!benchSplashShown) return; // let Frame 0 draw the splash message before running the hardware test
            runStartupBenchmark();
            last = Clock::now();
        }
        NextCue next = peekNext();
        plan(next);
        auto err = prep->error();
        if (!err.empty()) throw std::runtime_error(err);
        if (!started) {
            if (!cardReady(clock->now, style, targetQuality)) return;
            if (targetQuality != quality) applyQuality(targetQuality, autoSelected, autoBenchMs, false);
            started = true; last = Clock::now(); start = last;
            lastRecordedVisit = clock->visit;
            recordCurrentScene();
            if (announceAutoOnStart && mode != Mode::Preview && mode != Mode::Saver) {
                announceAutoOnStart = false;
                if (gpu.softwareAdapter) say(L"Graphics: Low fidelity (auto \u2022 software renderer)");
                else {
                    wchar_t msg[128];
                    swprintf(msg, 128, L"Graphics: %hs (auto \u2022 %.0f fps test)", qualityName(quality), 1000.0 / std::max(autoBenchMs, 0.1));
                    say(msg);
                }
            }
        }
        if (targetQuality != quality && cardReady(clock->now, style, targetQuality) &&
            (!clock->fading || cardReady(clock->incoming, style, targetQuality))) {
            applyQuality(targetQuality, false, 0.0, true);
        }
        bool nextReady = cardReady(next.incoming, style) && wipeReady(next.fade, style);
        if (pendingCut && (clock->fading || nextReady)) { clock->cut(); pendingCut = false; styleFade = -1; }
        if (pendingCue && nextReady) { clock->cue(); pendingCue = false; }
        // Style switch once the current postcard(s) and any active wipe actor exist in the new style.
        if (targetStyle != style && cardReady(clock->now, targetStyle) &&
            (!clock->fading || (cardReady(clock->incoming, targetStyle) && wipeReady(clock->fade, targetStyle)))) {
            fromStyle = style; style = targetStyle; styleFade = clock->fading ? -1 : 0; outgoingFrozen = false;
            saveStyle(style); say(widen(styleName(style)));
        }
        if (!paused) {
            bool wasFading = clock->fading;
            clock->tick(dt, nextReady);
            if (clock->fading && !wasFading) styleFade = -1;
            if (styleFade >= 0) { styleFade += dt; if (styleFade >= .8) styleFade = -1; }
        }
        if (started && clock->visit != lastRecordedVisit) {
            lastRecordedVisit = clock->visit;
            recordCurrentScene();
        }
    }

    void renderCard(const Playing& p, Style s, int slot, RenderReuse reuse = RenderReuse::None) {
        FrameDesc f; world->compose(f, postcard(p, s));
        renderer->render(f, slot, frameIndex, reuse);
    }

    bool outgoingFrozen = false;

    void frame(double dt) {
        if (resized) { resized = false; resizeSwapChain(); }
        update(dt);
        D2D1_RECT_F pic = pictureRect();
        fitRenderer(pic);
        auto* c = gpu.ctx.Get();
        float black[4] = {0, 0, 0, 1};
        c->ClearRenderTargetView(backRTV.Get(), black);
        int cards = 0;
        TransitionParams tr;
        tr.id = -1;
        tr.style = style;
        tr.quality = quality;
        tr.time = float(std::fmod(clock->weather, 3600.0));
        if (started) {
            timer.begin(c);
            RenderReuse outReuse = RenderReuse::None;
            if (clock->fading) {
                float p = clamp(float(clock->phase / JourneyClock::fadeSeconds), 0.f, 1.f);
                if (p > 0.6f) {
                    outReuse = outgoingFrozen ? RenderReuse::Frozen : RenderReuse::Capture;
                    outgoingFrozen = true;
                } else {
                    outgoingFrozen = false;
                }
            } else {
                outgoingFrozen = false;
            }
            renderCard(clock->now, styleFade >= 0 ? fromStyle : style, 0, outReuse); cards = 1;
            if (clock->fading) {
                renderCard(clock->incoming, style, 1); cards = 2;
                tr.id = int(clock->fade.id);
                tr.progress = clamp(float(clock->phase / JourneyClock::fadeSeconds), 0.f, 1.f);
                tr.seed = clock->fade.shaderSeed;
                for (int k = 0; k < 4; ++k) tr.extra[k] = clock->fade.extra[k];
                if (isActorWipe(clock->fade.id)) {
                    FrameDesc wf; float edgeX = 0.5f, soft = 0.085f;
                    world->composeWipe(wf, clock->fade.id, tr.progress, clock->fade.wipeDir, clock->fade.seed, style, edgeX, soft);
                    renderer->renderWipe(wf, frameIndex);
                    tr.extra[0] = edgeX; tr.extra[1] = clock->fade.wipeDir; tr.extra[2] = soft;
                    tr.extra[3] = (clock->fade.id == Transition::WipeSantaSleigh) ? 1.f : 0.f;
                    tr.hasWipe = true;
                }
            } else if (styleFade >= 0) {
                renderCard(clock->now, style, 1); cards = 2;
                tr.id = -1;
                tr.progress = clamp(float(styleFade / .8), 0.f, 1.f);
            }
            renderer->present(backRTV.Get(), int(pic.left), int(pic.top), int(pic.right - pic.left), int(pic.bottom - pic.top), tr);
            timer.end(c, cards);
            if (!paused) frameIndex++;
            if (snapRequested) { snapRequested = false; snapshot(pic); }
        }
        Overlay::Content oc;
        if (!started) {
            oc.splash = !benchDone
                ? L"Winter Postcards 2  \u2022  measuring graphics performance\u2026"
                : L"Winter Postcards 2  \u2022  preparing the first postcard\u2026";
        }
        if (mode != Mode::Preview && mode != Mode::Saver) {
            double age = seconds(labelAt);
            if (paused && label.empty()) { oc.label = L"Paused"; oc.labelAlpha = 1; }
            else if (!label.empty() && age < 3.0) { oc.label = label; oc.labelAlpha = float(std::min(1.0, std::min(age / .15, (3.0 - age) / .6))); }
            if (targetStyle != style) { oc.label = L"Preparing " + widen(styleName(targetStyle)) + L"\u2026"; oc.labelAlpha = 1; }
            else if (targetQuality != quality) { oc.label = L"Preparing " + widen(qualityName(targetQuality)) + L"\u2026"; oc.labelAlpha = 1; }
            else if ((pendingCue || pendingCut) && started) { oc.label = L"Preparing the next postcard\u2026"; oc.labelAlpha = 1; }
            helpCard(oc);
            if (showStats) {
                wchar_t s[360]; auto& n = clock->now;
                std::wstring trInfo = clock->fading ? (L"  \u2022  fade: " + widen(transitionName(clock->fade.id))) : L"";
                swprintf(s, 360, L"%.0f fps  \u2022  GPU %.1f ms/card  \u2022  %hs (%dx AA)  \u2022  %dx%d (%d%%)  \u2022  story %d plate %d seed %u  t %.1f s  hold %.0f/%.0f s%ls",
                         fps, gpuCardMs, qualityShort(quality), renderer->sampleCount(), renderer->width(), renderer->height(),
                         int(std::lround(scalesFor(quality)[level] * 100.f)), int(n.card.story), n.card.plate, n.card.seed,
                         n.clock, n.holdAge, clock->hold(), trInfo.c_str());
                oc.stats = s;
            }
        }
        if (dt > 0 && started) fps = fps <= 0 ? 1 / dt : fps + (1 / dt - fps) * .05;
        overlay.draw(pic, oc);
        HRESULT hr = swap->Present(1, 0);
        if (!benchDone) benchSplashShown = true;
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            if (mode == Mode::Saver || mode == Mode::Preview) { done = true; return; }
            throw std::runtime_error("The graphics device was removed");
        }
        adapt();
        updateTitle();
    }

    bool overlayAnimating() const {
        return ((helpPage || quitAsk) && seconds(cardAt) < .3) || (!label.empty() && seconds(labelAt) < 3.2);
    }
    static double seconds(Clock::time_point since) { return std::chrono::duration<double>(Clock::now() - since).count(); }
    void say(std::wstring s) { label = std::move(s); labelAt = Clock::now(); }

    // ------------------------------------------------------------ help card (H, F1) and the quit question (Esc)
    void openCard() { if (!helpPage && !quitAsk) cardAt = Clock::now(); helpAt = Clock::now(); }
    void nextHelpPage() { openCard(); helpPage = (helpPage + 1) % 3; }
    void askQuit() { openCard(); quitAsk = true; helpPage = 1; }
    void closeCard() { quitAsk = false; helpPage = 0; }
    // The quit question takes every plain key: Y or Enter quits, N or Esc keeps watching, H turns the page.
    void quitKey(WPARAM key) {
        helpAt = Clock::now();
        if (key == 'Y' || key == VK_RETURN) done = true;
        else if (key == 'N' || key == VK_ESCAPE) closeCard();
        else if (key == 'H' || key == VK_F1) helpPage = helpPage == 1 ? 2 : 1;
    }
    std::wstring upcomingTransitions() const {
        JourneyClock sim = *clock;
        std::wstring s = L"Upcoming transitions: ";
        for (int k = 0; k < 4; ++k) {
            if (sim.fading && k == 0) {
                s += widen(transitionName(sim.fade.id));
                sim.finish();
            } else {
                if (sim.fading) sim.finish();
                sim.cue();
                if (k) s += L"  \u2192  ";
                s += widen(transitionName(sim.fade.id));
                sim.finish();
            }
        }
        return s;
    }
    void helpCard(Overlay::Content& oc) {
        if ((helpPage || quitAsk) && seconds(helpAt) > kCardSeconds) closeCard();
        if (!helpPage) return;
        oc.helpAlpha = float(std::min(1.0, seconds(cardAt) / .2));
        std::wstring built = widen(__DATE__);
        if (built.size() > 4 && built[4] == L' ') built.erase(4, 1);  // "Dec  5 2026"
        oc.helpSubtitle = L"Version " + widen(help::kVersion) + L"  \u2022  built " + built + L"  \u2022  github.com/BigSamYork/Winter-Postcards-2";
        if (quitAsk) {
            oc.helpPrompt = widen(help::kQuitQuestion);
            oc.helpPromptKeys = L"Y or Enter: quit        N or Esc: keep watching";
        }
        if (helpPage == 1) {
            oc.helpTitle = L"Winter Postcards 2  \u2022  " + widen(styleName(style)) + L"  \u2022  " + widen(qualityName(quality));
            for (auto& k : help::kKeys) oc.helpRows.emplace_back(widen(k.keys), widen(k.what));
            oc.helpFooter = upcomingTransitions() + L"\n" + (quitAsk ? L"H: revision history" : L"Page 1 of 2  \u2022  H: revision history");
        } else {
            oc.helpTitle = L"Revision history";
            for (auto& r : help::kHistory) oc.helpRows.emplace_back(widen(r.when), widen(r.what));
            oc.helpFooter = quitAsk ? L"H: keys  \u2022  The full history is CHANGELOG.md"
                                    : L"Page 2 of 2  \u2022  H: close  \u2022  The full history is CHANGELOG.md";
        }
    }

    // Dynamic resolution: one postcard must fit the 60 Hz budget (crossfades, which draw two, may run
    // nearer 30 fps). A capable GPU stays at 100 %; weaker ones trade resolution for smoothness.
    void adapt() {
        const float* scales = scalesFor(quality);
        double ms; int cards;
        while (timer.poll(gpu.ctx.Get(), ms, cards)) {
            if (cards > 0) gpuCardMs = ms / cards;
            if (mode == Mode::Preview || cards == 0 || seconds(start) < 4) continue;
            double card = ms / cards;
            cardMs = cardMs < 0 ? card : cardMs + (card - cardMs) * .08;
            double worst = cardMs, t = seconds(start);
            if (worst > budgetMs && level < kLevels - 1) { if (overSince < 0) overSince = t; } else overSince = -1;
            if (overSince >= 0 && t - overSince > 1.5) { level++; overSince = underSince = cardMs = -1; return; }
            float s0 = scales[level], s1 = level ? scales[level - 1] : s0;
            if (level > 0 && worst * (s1 * s1) / (s0 * s0) < budgetMs * .8) { if (underSince < 0) underSince = t; } else underSince = -1;
            if (underSince >= 0 && t - underSince > 8) { level--; overSince = underSince = cardMs = -1; return; }
        }
    }

    void updateTitle() {
        if (fullscreen || mode == Mode::Preview) return;
        std::wstring t = std::wstring(kCaption) + L" - " + widen(title(clock->now.card.story)) + L" [" + widen(styleName(style))
                       + L", " + widen(qualityShort(quality)) + L"]";
        if (clock->fading) t += L" (" + widen(transitionName(clock->fade.id)) + L")";
        if (!label.empty() && seconds(labelAt) < 3) t += L" - " + label;
        if (paused) t += L" (paused)";
        if (t != titleShown) { SetWindowTextW(hwnd, t.c_str()); titleShown = t; }
    }

    // Saves the on-screen picture (before text) to Pictures\Winter Postcards 2.
    void snapshot(const D2D1_RECT_F& pic) {
        try {
            ComPtr<ID3D11Texture2D> bb; check(swap->GetBuffer(0, IID_PPV_ARGS(&bb)), "back buffer");
            D3D11_TEXTURE2D_DESC d{}; bb->GetDesc(&d); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
            ComPtr<ID3D11Texture2D> st; check(gpu.dev->CreateTexture2D(&d, nullptr, &st), "snapshot texture");
            gpu.ctx->CopyResource(st.Get(), bb.Get());
            D3D11_MAPPED_SUBRESOURCE m{}; check(gpu.ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m), "snapshot map");
            int x0 = int(pic.left), y0 = int(pic.top), w = int(pic.right - pic.left), h = int(pic.bottom - pic.top);
            std::vector<uint8_t> rgba(size_t(w) * h * 4);
            for (int y = 0; y < h; y++) {
                const uint8_t* row = (const uint8_t*)m.pData + size_t(y0 + y) * m.RowPitch + size_t(x0) * 4;
                for (int x = 0; x < w; x++) {
                    uint8_t* o = &rgba[(size_t(y) * w + x) * 4];
                    o[0] = row[x * 4 + 2]; o[1] = row[x * 4 + 1]; o[2] = row[x * 4]; o[3] = 255;
                }
            }
            gpu.ctx->Unmap(st.Get(), 0);
            PWSTR pics = nullptr; std::wstring dir;
            if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &pics))) dir = pics;
            CoTaskMemFree(pics);
            dir += L"\\Winter Postcards 2"; CreateDirectoryW(dir.c_str(), nullptr);
            SYSTEMTIME tm; GetLocalTime(&tm);
            wchar_t name[96]; swprintf(name, 96, L"\\WP2-%04d%02d%02d-%02d%02d%02d.png", tm.wYear, tm.wMonth, tm.wDay, tm.wHour, tm.wMinute, tm.wSecond);
            writeImage(dir + name, w, h, rgba);
            say(L"Saved Pictures\\Winter Postcards 2" + std::wstring(name));
        } catch (const std::exception&) { say(L"The picture could not be saved"); }
    }

    // ------------------------------------------------------------ controls (see the original journey.hpp)
    void call(WPARAM key) {
        auto& p = clock->now;
        Guest scheduled = visits(p.card.story, p.card.plate, p.card.seed).cast;
        double elapsed = p.clock - arrivalStart(p.card.seed);
        bool bear = key == 'B';
        if (!clock->fading && (bear ? p.bearStart : p.yetiStart) < 0 && elapsed >= 0 &&
            (elapsed < kTrailSeconds || (!bear && (p.card.plate == 4 || (p.card.plate == 29 && p.card.story != Story::Snowballs)))) &&
            scheduled == (bear ? Guest::Bears : Guest::Yeti)) {
            say(bear ? L"Polar bears on the trail" : L"Yeti on the trail"); return;
        }
        clock->call(bear ? Story::Bears : Story::Yeti);
        say((bear ? clock->bearPending : clock->yetiPending) ? L"Wildlife requested for the next snowy trail" : bear ? L"Polar bears on the trail" : L"Yeti on the trail");
    }
    void hold(int val) {
        if (val != clock->settingSeconds) {
            if (!saveHold(val)) { MessageBoxW(hwnd, L"The new scene hold could not be saved. The setting was not changed.", kCaption, MB_OK | MB_ICONERROR); return; }
            clock->settingSeconds = val;
        }
        say(val < 0 ? L"Scene hold: original timing" : val == 0 ? L"Scene hold: 60-120 seconds" : L"Scene hold: " + std::to_wstring(val) + L" seconds");
    }
    // Returns true if the key is a show key (handled); false for other keys.
    bool showKey(WPARAM key, bool repeat) {
        bool digit = (key >= '0' && key <= '9') || (key >= VK_NUMPAD0 && key <= VK_NUMPAD9);
        bool qualKey = key == 'Q' || key == 'L' || key == 'M' || key == 'U';
        bool known = key == 'P' || key == VK_PAUSE || key == VK_RIGHT || key == VK_SPACE || key == 'N' || key == VK_NEXT || key == 'B' || key == 'Y' ||
                     key == 'A' || digit || key == 'G' || key == 'S' || qualKey;
        if (!known) return false;
        if (repeat || !clock) return true;
        if (key == 'P' || key == VK_PAUSE) { paused = !paused; if (!paused) last = Clock::now(); label.clear(); return true; }
        if (key == 'G') { garage = !garage; return true; }
        if (key == 'S') { targetStyle = targetStyle == Style::Storybook ? Style::Miniature : Style::Storybook; if (targetStyle == style) say(widen(styleName(style))); return true; }
        if (qualKey) {
            Quality nextQ = key == 'L' ? Quality::Low
                          : key == 'M' ? Quality::Medium
                          : key == 'U' ? Quality::High
                                       : Quality((int(targetQuality) + 1) % 3);
            if (!started) {
                targetQuality = nextQ;
                plannedKeys.clear();
            } else if (cardReady(clock->now, style, nextQ) && (!clock->fading || cardReady(clock->incoming, style, nextQ))) {
                applyQuality(nextQ, false, 0.0, true);
            } else {
                targetQuality = nextQ;
                plannedKeys.clear();
            }
            return true;
        }
        if (!started) return true;
        if (key == VK_RIGHT || key == VK_SPACE) { if (!clock->fading) pendingCue = true; return true; }
        if (key == 'N' || key == VK_NEXT) { pendingCut = true; pendingCue = false; return true; }
        if (key == 'B' || key == 'Y') { call(key); return true; }
        hold(key == 'A' ? -1 : int(key >= VK_NUMPAD0 ? key - VK_NUMPAD0 : key - '0') * 10);
        return true;
    }

    bool message(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) {
        result = 0;
        switch (msg) {
        case WM_ERASEBKGND: result = 1; return true;
        case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps); return true; }
        case WM_SIZE: resized = true; return false;
        case WM_SETCURSOR:
            if ((fullscreen || mode == Mode::Saver) && LOWORD(lp) == HTCLIENT) { SetCursor(nullptr); result = TRUE; return true; }
            return false;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: {
            if (mode == Mode::Preview) return false;
            bool repeat = (lp & (1L << 30)) != 0;
            if (quitAsk && msg == WM_KEYDOWN) { if (!repeat) quitKey(wp); return true; }
            if (msg == WM_KEYDOWN && showKey(wp, repeat)) return true;
            if (mode == Mode::Saver || (msg == WM_SYSKEYDOWN && wp == VK_F4)) { done = true; return true; }
            if (repeat) return true;
            if (wp == VK_ESCAPE) { askQuit(); return true; }
            if ((msg == WM_SYSKEYDOWN && wp == VK_RETURN) || (msg == WM_KEYDOWN && (wp == 'F' || wp == VK_F11))) { setFullscreen(!fullscreen); return true; }
            if (msg == WM_KEYDOWN && (wp == 'H' || wp == VK_F1)) { nextHelpPage(); return true; }
            if (msg == WM_KEYDOWN && wp == VK_F2) { showStats = !showStats; return true; }
            if (msg == WM_KEYDOWN && wp == VK_F12) { snapRequested = true; return true; }
            return false;
        }
        case WM_MOUSEMOVE:
            if (mode == Mode::Saver && seconds(start) > 1) {
                POINT pt{};
                if (GetCursorPos(&pt) && (std::abs(pt.x - mouse0.x) > 5 || std::abs(pt.y - mouse0.y) > 5)) done = true;
            }
            return false;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_MOUSEWHEEL:
            if (mode == Mode::Saver) done = true;
            return false;
        case WM_ACTIVATEAPP: if (mode == Mode::Saver && !wp && seconds(start) > 1) done = true; return false;
        case WM_CLOSE: case WM_DESTROY: done = true; return true;
        }
        return false;
    }
    static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        LRESULT r = 0;
        if (self && self->hwnd == w && self->message(msg, wp, lp, r)) return r;
        return DefWindowProcW(w, msg, wp, lp);
    }
};

Options parse() {
    int argc = 0; LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!args) throw std::runtime_error("Cannot read the command line");
    std::vector<std::wstring> av(args, args + argc); LocalFree(args);
    Options o;
    std::wstring exe = av[0]; for (auto& ch : exe) ch = wchar_t(towlower(ch));
    bool scr = exe.size() > 4 && exe.substr(exe.size() - 4) == L".scr";
    if (argc == 1 && scr) o.mode = Mode::Saver;
    for (int i = 1; i < argc; i++) {
        std::wstring a = av[size_t(i)]; for (auto& ch : a) ch = wchar_t(towlower(ch));
        auto next = [&]() -> std::wstring { if (i + 1 >= argc) throw std::runtime_error("Missing value after an option"); return av[size_t(++i)]; };
        if (a == L"/w") o.mode = Mode::Window;
        else if (a == L"/s") o.mode = Mode::Saver;
        else if (a == L"/show") o.mode = Mode::Show;
        else if (a == L"/garage") o.garage = true;
        else if (a == L"/c" || a.rfind(L"/c:", 0) == 0) o.mode = Mode::Config;
        else if (a == L"/p" || a.rfind(L"/p:", 0) == 0) {
            std::wstring h = a.size() > 3 ? a.substr(3) : next(); wchar_t* end = nullptr;
            o.parent = reinterpret_cast<HWND>(UINT_PTR(wcstoull(h.c_str(), &end, 0)));
            if (!end || *end || !IsWindow(o.parent)) throw std::runtime_error("Invalid preview window");
            o.mode = Mode::Preview;
        }
        else if (a == L"/storybook") o.style = 0;
        else if (a == L"/miniature") o.style = 1;
        else if (a == L"/low" || a == L"--low") o.quality = 0;
        else if (a == L"/medium" || a == L"--medium") o.quality = 1;
        else if (a == L"/high" || a == L"--high") o.quality = 2;
        else if (a == L"/auto" || a == L"--auto") o.quality = -1;
        else if (a == L"/seed") { o.seed = uint32_t(wcstoul(next().c_str(), nullptr, 0)); o.seeded = true; }
        else if (a == L"/card") { o.cardStory = _wtoi(next().c_str()); o.cardPlate = _wtoi(next().c_str()); }
        else throw std::runtime_error("Use /w for a window, /garage for garage framing, /s for screen saver mode or /c for the key list.");
    }
    return o;
}

Mode gMode = Mode::Show;
} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    int result = 0;
    try {
        Options o = parse(); gMode = o.mode;
        if (o.mode == Mode::Config) { MessageBoxW(nullptr, aboutText().c_str(), kCaption, MB_OK); return 0; }
        auto app = std::make_unique<App>(o);
        app->create(inst);
        app->run();
        // Worker threads may be mid-build; the OS reclaims everything faster than an orderly join.
        ExitProcess(0);
    } catch (const std::exception& e) {
        if (gMode != Mode::Preview) MessageBoxA(nullptr, e.what(), "Winter Postcards 2", MB_OK | MB_ICONERROR);
        result = 1;
    }
    CoUninitialize();
    return result;
}
