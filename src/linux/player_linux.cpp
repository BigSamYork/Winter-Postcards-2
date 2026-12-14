// Native Linux SDL2 + OpenGL 4.5 player for Winter Postcards 2.
// Full parity with Windows/macOS: Storybook/Miniature live dissolve, all 43 postcards & 17 transitions,
// background Preparer thread, XDG config persistence, full keyboard controls, F12 screenshots,
// plus headless `--shot <out.png> <story> <plate> <time> [seed] [style]` mode for CI verification.
#include "gl_loader.hpp"
#include "../core/image.hpp"
#include "../render/renderer.hpp"
#include "../show/help.hpp"
#include "../show/show.hpp"
#include "../world/world.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace wp {
namespace {

using Clock = std::chrono::steady_clock;

std::wstring utf8ToWstring(const std::string& s) {
    std::wstring out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(wchar_t(c));
    return out;
}

std::string prefsPath() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    std::string base = (xdg && *xdg) ? std::string(xdg) : (home && *home ? std::string(home) + "/.config" : ".");
    std::string dir = base + "/winter-postcards-2";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir + "/prefs.cfg";
}

void loadPrefs(int& holdSec, Style& st, uint64_t& seenScenes) {
    holdSec = -1; st = Style::Storybook; seenScenes = 0;
    std::ifstream f(prefsPath());
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("SceneHold=", 0) == 0) {
            int v = std::atoi(line.c_str() + 10);
            if (v >= 0 && v <= 90 && v % 10 == 0) holdSec = v;
        } else if (line.rfind("Style=", 0) == 0) {
            st = (std::atoi(line.c_str() + 6) == 1) ? Style::Miniature : Style::Storybook;
        } else if (line.rfind("SeenScenes=", 0) == 0) {
            seenScenes = std::strtoull(line.c_str() + 11, nullptr, 10);
        }
    }
}

void savePrefs(int holdSec, Style st, uint64_t seenScenes) {
    std::ofstream f(prefsPath());
    if (!f) return;
    if (holdSec >= 0) f << "SceneHold=" << holdSec << "\n";
    f << "Style=" << int(st) << "\n";
    if (seenScenes != 0) f << "SeenScenes=" << seenScenes << "\n";
}

struct PrepJob {
    std::string key; PostcardIn in; double from = 0, to = 0;
    bool isWipe = false; Transition wipeId = Transition::Crossfade; uint32_t wipeSeed = 0;
};

class LinuxPreparer {
public:
    explicit LinuxPreparer(World& w) : world(w), worker([this] { loop(); }) {}
    ~LinuxPreparer() {
        { std::lock_guard<std::mutex> l(m); quit = true; }
        cancel = true; cv.notify_all();
        if (worker.joinable()) worker.join();
    }
    void want(const std::vector<PrepJob>& jobs) {
        std::lock_guard<std::mutex> l(m);
        queue.clear();
        for (auto& j : jobs) if (!done.count(j.key) && j.key != running) queue.push_back(j);
        if (!queue.empty()) cv.notify_one();
    }
    bool ready(const std::string& key) { std::lock_guard<std::mutex> l(m); return done.count(key) > 0; }
    std::string error() { std::lock_guard<std::mutex> l(m); return failure; }
private:
    void loop() {
        for (;;) {
            PrepJob j;
            {
                std::unique_lock<std::mutex> l(m);
                cv.wait(l, [&] { return quit || !queue.empty(); });
                if (quit) return;
                j = queue.front(); queue.pop_front(); running = j.key;
            }
            bool ok = false; std::string err;
            try {
                ok = j.isWipe ? world.prepareWipe(j.wipeId, j.in.style, j.wipeSeed, &cancel)
                              : world.prepare(j.in, j.from, j.to, &cancel);
            } catch (const std::exception& e) {
                err = e.what(); ok = true;
            }
            std::lock_guard<std::mutex> l(m);
            running.clear();
            if (ok) done.insert(j.key);
            if (!err.empty() && failure.empty()) failure = err;
        }
    }
    World& world;
    std::mutex m; std::condition_variable cv;
    std::deque<PrepJob> queue; std::set<std::string> done; std::string running, failure;
    std::atomic<bool> cancel{false}; bool quit = false;
    std::thread worker;
};

struct LaunchOpts {
    bool fullscreen = false, garage = false;
    bool hasStyle = false; Style style = Style::Storybook;
    bool hasSeed = false; uint32_t seed = 0;
    bool hasCard = false; Story story = Story::Quiet; int plate = 2;
    bool shotMode = false;
    std::string shotPath;
    double shotTime = 10.0;
};

LaunchOpts parseArgs(int argc, char** argv) {
    LaunchOpts o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--fullscreen" || a == "-f") o.fullscreen = true;
        else if (a == "--window" || a == "/w") o.fullscreen = false;
        else if (a == "--garage" || a == "/garage") o.garage = true;
        else if (a == "--storybook" || a == "/storybook") { o.hasStyle = true; o.style = Style::Storybook; }
        else if (a == "--miniature" || a == "/miniature") { o.hasStyle = true; o.style = Style::Miniature; }
        else if ((a == "--seed" || a == "/seed") && i + 1 < argc) { o.hasSeed = true; o.seed = uint32_t(std::strtoul(argv[++i], nullptr, 0)); }
        else if ((a == "--card" || a == "/card") && i + 2 < argc) {
            o.hasCard = true;
            o.story = Story(std::clamp(std::atoi(argv[++i]), 0, int(Story::Count) - 1));
            o.plate = std::atoi(argv[++i]);
        } else if (a == "--shot" && i + 4 < argc) {
            o.shotMode = true;
            o.shotPath = argv[++i];
            o.story = Story(std::clamp(std::atoi(argv[++i]), 0, int(Story::Count) - 1));
            o.plate = std::atoi(argv[++i]);
            o.shotTime = std::atof(argv[++i]);
            if (i + 1 < argc) { o.hasSeed = true; o.seed = uint32_t(std::strtoul(argv[++i], nullptr, 0)); }
            if (i + 1 < argc) { o.hasStyle = true; o.style = std::atoi(argv[++i]) == 1 ? Style::Miniature : Style::Storybook; }
        }
    }
    return o;
}

std::string cardKey(const Playing& p, Style s) {
    return std::to_string(int(p.card.story)) + "/" + std::to_string(p.card.plate) + "/" + std::to_string(p.card.seed) + "/" + std::to_string(int(s));
}
std::string wipeKey(const FadePlan& fp, Style s) {
    return "wipe/" + std::to_string(int(fp.id)) + "/" + std::to_string(fp.seed) + "/" + std::to_string(int(s));
}

} // namespace
} // namespace wp

int main(int argc, char** argv) {
    using namespace wp;
    LaunchOpts opts = parseArgs(argc, argv);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    Uint32 winFlags = SDL_WINDOW_OPENGL | (opts.shotMode ? SDL_WINDOW_HIDDEN : (SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN));
    if (opts.fullscreen && !opts.shotMode) winFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    SDL_Window* win = SDL_CreateWindow("Winter Postcards 2", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 600, winFlags);
    if (!win) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glCtx = SDL_GL_CreateContext(win);
    if (!glCtx) {
        std::fprintf(stderr, "SDL_GL_CreateContext (OpenGL 4.5 Core) failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win); SDL_Quit();
        return 1;
    }
    SDL_GL_SetSwapInterval(1);

    try {
        Gpu gpu;
        gpu.create(false);
        Renderer renderer;
        renderer.init(gpu, 1280, 600, 4);
        Library lib(gpu);
        World world(gpu, lib);

        if (opts.shotMode) {
            PostcardIn in;
            in.story = int(opts.story); in.plate = opts.plate; in.time = opts.shotTime;
            in.seed = opts.hasSeed ? opts.seed : 1u;
            in.style = opts.hasStyle ? opts.style : Style::Storybook;
            in.evening = opts.shotTime; in.showKey = in.seed;
            world.prepare(in, std::max(0.0, opts.shotTime - 1.0), opts.shotTime + 1.0);
            FrameDesc f; world.compose(f, in);
            renderer.render(f, 0, 0);
            std::vector<uint8_t> rgba;
            renderer.readback(0, rgba);
            writeImage(utf8ToWstring(opts.shotPath), renderer.width(), renderer.height(), rgba);
            std::printf("Rendered %s (%dx%d)\n", opts.shotPath.c_str(), renderer.width(), renderer.height());
            SDL_GL_DeleteContext(glCtx); SDL_DestroyWindow(win); SDL_Quit();
            return 0;
        }

        int savedHold = -1; Style savedStyle = Style::Storybook; uint64_t shownMask = 0;
        loadPrefs(savedHold, savedStyle, shownMask);
        bool trackSeen = !opts.hasSeed && !opts.hasCard;
        if (!trackSeen) shownMask = 0;
        uint32_t seed = opts.hasSeed ? opts.seed : std::random_device{}();
        JourneyClock clock(seed, shownMask);
        clock.settingSeconds = savedHold;
        if (opts.hasCard) clock.force(opts.story, opts.plate, seed);
        Style style = opts.hasStyle ? opts.style : savedStyle;
        Style targetStyle = style, fromStyle = style;
        Quality quality = Quality::Medium;
        bool garage = opts.garage, paused = false, started = false, outgoingFrozen = false;
        bool fullscreen = opts.fullscreen, pendingCue = false, pendingCut = false, snapReq = false;
        double styleFade = -1.0;
        uint32_t frameIndex = 0, lastRecordedVisit = ~0u;
        auto recordCurrentScene = [&]() {
            if (!trackSeen) return;
            const auto& all = deckCards();
            uint64_t full = all.size() >= 64 ? ~uint64_t(0) : ((uint64_t(1) << all.size()) - 1u);
            shownMask &= full;
            for (size_t i = 0; i < all.size(); ++i) {
                if (all[i].story == clock.now.card.story && all[i].plate == clock.now.card.plate) {
                    shownMask |= (uint64_t(1) << i);
                    if ((shownMask & full) == full) shownMask = (uint64_t(1) << i);
                    savePrefs(clock.settingSeconds, style, shownMask);
                    break;
                }
            }
        };
        std::string plannedKeys, titleShown;
        LinuxPreparer prep(world);

        auto postcard = [&](const Playing& p, Style s) {
            PostcardIn in;
            in.story = int(p.card.story); in.plate = p.card.plate; in.time = p.clock; in.seed = p.card.seed;
            in.bearStart = p.bearStart; in.yetiStart = p.yetiStart; in.evening = clock.weather; in.showKey = clock.key;
            in.style = s; in.quality = quality; in.frameIndex = frameIndex;
            return in;
        };
        auto job = [&](const Playing& p, Style s) {
            PrepJob j; j.key = cardKey(p, s); j.in = postcard(p, s); j.from = p.clock;
            j.to = p.card.story == Story::Elves ? std::max(p.clock, kElfFarewell) + 5 : p.clock + 135;
            return j;
        };
        auto wipeJob = [&](const FadePlan& fp, Style s) {
            PrepJob j; j.key = wipeKey(fp, s); j.in.style = s; j.isWipe = true; j.wipeId = fp.id; j.wipeSeed = fp.seed;
            return j;
        };

        auto last = Clock::now();
        // H / F1: the help in a message box (keys, then the revision history). Esc: the same box asking
        // "Are you sure you want to quit?"; returns true to quit. Without message boxes Esc quits at once.
        auto helpBox = [&](bool quit) {
            enum { Quit = 1, Close, Flip };
            for (int page = 1;;) {
                std::string msg = quit ? std::string(help::kQuitQuestion) + "\n\n" : std::string();
                if (page == 1) {
                    msg += std::string("Winter Postcards 2, version ") + help::kVersion + "\n\n";
                    for (auto& k : help::kKeys) if (!k.needsOverlay) msg += std::string(k.keys) + ":  " + k.what + "\n";
                } else {
                    msg += std::string("Revision history (version ") + help::kVersion + "; the full history is CHANGELOG.md)\n\n";
                    for (auto& r : help::kHistory) msg += std::string(r.when) + ":  " + r.what + "\n";
                }
                SDL_MessageBoxButtonData buttons[3]; int n = 0;
                if (quit) buttons[n++] = {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, Quit, "Quit"};
                buttons[n++] = {quit ? Uint32(SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT)
                                     : Uint32(SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT),
                                Close, quit ? "Keep watching" : "Close"};
                buttons[n++] = {0, Flip, page == 1 ? "Revision history" : "Keys"};
                SDL_MessageBoxData box{SDL_MESSAGEBOX_INFORMATION, win, quit ? "Quit Winter Postcards 2?" : "Winter Postcards 2 help",
                                       msg.c_str(), n, buttons, nullptr};
                int hit = Close;
                if (SDL_ShowMessageBox(&box, &hit) != 0) return quit;
                if (hit == Flip) { page = 3 - page; continue; }
                return hit == Quit;
            }
        };
        bool running = true;
        while (running) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) running = false;
                else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                    SDL_Keycode k = ev.key.keysym.sym;
                    if (k == SDLK_ESCAPE) { if (helpBox(true)) running = false; last = Clock::now(); }
                    else if (k == SDLK_h || k == SDLK_F1) { helpBox(false); last = Clock::now(); }
                    else if (k == SDLK_s) targetStyle = (targetStyle == Style::Storybook) ? Style::Miniature : Style::Storybook;
                    else if (k == SDLK_l) { quality = Quality::Low; renderer.setQuality(quality); plannedKeys.clear(); outgoingFrozen = false; }
                    else if (k == SDLK_m) { quality = Quality::Medium; renderer.setQuality(quality); plannedKeys.clear(); outgoingFrozen = false; }
                    else if (k == SDLK_u) { quality = Quality::High; renderer.setQuality(quality); plannedKeys.clear(); outgoingFrozen = false; }
                    else if (k == SDLK_q) { quality = Quality((int(quality) + 1) % 3); renderer.setQuality(quality); plannedKeys.clear(); outgoingFrozen = false; }
                    else if (k == SDLK_SPACE || k == SDLK_RIGHT) pendingCue = true;
                    else if (k == SDLK_n || k == SDLK_PAGEDOWN) pendingCut = true;
                    else if (k == SDLK_p || k == SDLK_PAUSE) paused = !paused;
                    else if (k == SDLK_b) clock.call(Story::Bears);
                    else if (k == SDLK_y) clock.call(Story::Yeti);
                    else if (k == SDLK_g) garage = !garage;
                    else if (k == SDLK_f || k == SDLK_F11) {
                        fullscreen = !fullscreen;
                        SDL_SetWindowFullscreen(win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    } else if (k == SDLK_F12) snapReq = true;
                    else if (k == SDLK_a) { clock.settingSeconds = -1; savePrefs(-1, style, shownMask); }
                    else if (k == SDLK_0) { clock.settingSeconds = 0; savePrefs(0, style, shownMask); }
                    else if (k >= SDLK_1 && k <= SDLK_9) {
                        int sec = (int(k - SDLK_0)) * 10;
                        clock.settingSeconds = sec; savePrefs(sec, style, shownMask);
                    }
                }
            }

            auto now = Clock::now();
            double dt = std::min(0.1, std::chrono::duration<double>(now - last).count());
            last = now;

            // Plan background prep
            JourneyClock sim = clock;
            if (sim.fading) sim.finish();
            sim.cue();
            Playing nextInc = sim.incoming; FadePlan nextFade = sim.fade;
            {
                std::vector<PrepJob> jobs;
                Style other = style == Style::Storybook ? Style::Miniature : Style::Storybook;
                jobs.push_back(job(clock.now, targetStyle));
                if (clock.fading) {
                    jobs.push_back(job(clock.incoming, targetStyle));
                    if (isActorWipe(clock.fade.id)) jobs.push_back(wipeJob(clock.fade, targetStyle));
                }
                jobs.push_back(job(nextInc, targetStyle));
                if (isActorWipe(nextFade.id)) jobs.push_back(wipeJob(nextFade, targetStyle));
                if (targetStyle != style) { jobs.push_back(job(clock.now, style)); jobs.push_back(job(nextInc, style)); }
                else {
                    jobs.push_back(job(clock.now, other));
                    if (clock.fading) jobs.push_back(job(clock.incoming, other));
                    jobs.push_back(job(nextInc, other));
                }
                std::string keys; for (auto& j : jobs) keys += j.key + ";";
                if (keys != plannedKeys) { prep.want(jobs); plannedKeys = keys; }
            }
            if (auto err = prep.error(); !err.empty()) throw std::runtime_error(err);

            if (!started) {
                if (prep.ready(cardKey(clock.now, style))) {
                    started = true; last = Clock::now();
                    lastRecordedVisit = clock.visit;
                    recordCurrentScene();
                }
            }
            bool nextReady = prep.ready(cardKey(nextInc, style)) && (!isActorWipe(nextFade.id) || prep.ready(wipeKey(nextFade, style)));
            if (started) {
                if (pendingCut && (clock.fading || nextReady)) { clock.cut(); pendingCut = false; styleFade = -1; }
                if (pendingCue && nextReady) { clock.cue(); pendingCue = false; }
                if (targetStyle != style && prep.ready(cardKey(clock.now, targetStyle)) &&
                    (!clock.fading || prep.ready(cardKey(clock.incoming, targetStyle)))) {
                    fromStyle = style; style = targetStyle; styleFade = clock.fading ? -1 : 0; outgoingFrozen = false;
                    savePrefs(clock.settingSeconds, style, shownMask);
                }
                if (!paused) {
                    bool wasFading = clock.fading;
                    clock.tick(dt, nextReady);
                    if (clock.fading && !wasFading) styleFade = -1;
                    if (styleFade >= 0) { styleFade += dt; if (styleFade >= .8) styleFade = -1; }
                }
                if (clock.visit != lastRecordedVisit) {
                    lastRecordedVisit = clock.visit;
                    recordCurrentScene();
                }
            }

            int backW = 1280, backH = 600;
            SDL_GL_GetDrawableSize(win, &backW, &backH);
            float g = garage ? 800.f : 600.f;
            float sc = std::min(backW / 1280.f, backH / g);
            int pw = std::max(1, int(std::floor(1280.f * sc)));
            int ph = std::max(1, int(std::floor(600.f * sc)));
            int px = int(std::floor((backW - pw) * .5f));
            // OpenGL viewport Y is measured from bottom of window!
            int topY = int(std::floor((backH - g * sc) * .5f + (garage ? 200.f * sc : 0.f)));
            int py = backH - topY - ph;

            int rw = std::clamp(pw & ~1, 640, 2560);
            int rh = int(std::lround(rw * 600.0 / 1280.0));
            if (rw != renderer.width() || rh != renderer.height()) renderer.resize(rw, rh);

            if (!started) {
                gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, backW, backH);
                glClearColor(0.02f, 0.03f, 0.06f, 1.f);
                glClear(GL_COLOR_BUFFER_BIT);
                SDL_GL_SwapWindow(win);
                SDL_Delay(16);
                continue;
            }

            RenderReuse outReuse = RenderReuse::None;
            if (clock.fading) {
                float p = clamp(float(clock.phase / JourneyClock::fadeSeconds), 0.f, 1.f);
                if (p > 0.6f) { outReuse = outgoingFrozen ? RenderReuse::Frozen : RenderReuse::Capture; outgoingFrozen = true; }
                else outgoingFrozen = false;
            } else outgoingFrozen = false;

            {
                FrameDesc f; world.compose(f, postcard(clock.now, styleFade >= 0 ? fromStyle : style));
                renderer.render(f, 0, frameIndex, outReuse);
            }
            TransitionParams tr;
            tr.id = -1; tr.style = style; tr.time = float(std::fmod(clock.weather, 3600.0));
            if (clock.fading) {
                FrameDesc f; world.compose(f, postcard(clock.incoming, style));
                renderer.render(f, 1, frameIndex);
                tr.id = int(clock.fade.id);
                tr.progress = clamp(float(clock.phase / JourneyClock::fadeSeconds), 0.f, 1.f);
                tr.seed = clock.fade.shaderSeed;
                for (int k = 0; k < 4; ++k) tr.extra[k] = clock.fade.extra[k];
                if (isActorWipe(clock.fade.id)) {
                    FrameDesc wf; float edgeX = 0.5f, soft = 0.085f;
                    world.composeWipe(wf, clock.fade.id, tr.progress, clock.fade.wipeDir, clock.fade.seed, style, edgeX, soft);
                    renderer.renderWipe(wf, frameIndex);
                    tr.extra[0] = edgeX; tr.extra[1] = clock.fade.wipeDir; tr.extra[2] = soft;
                    tr.extra[3] = (clock.fade.id == Transition::WipeSantaSleigh) ? 1.f : 0.f;
                    tr.hasWipe = true;
                }
            } else if (styleFade >= 0) {
                FrameDesc f; world.compose(f, postcard(clock.now, style));
                renderer.render(f, 1, frameIndex);
                tr.id = -1; tr.progress = clamp(float(styleFade / .8), 0.f, 1.f);
            }

            renderer.present(nullptr, nullptr, px, py, pw, ph, tr);
            SDL_GL_SwapWindow(win);
            if (!paused) frameIndex++;

            if (snapReq) {
                snapReq = false;
                const char* home = std::getenv("HOME");
                std::string dir = (home && *home ? std::string(home) : ".") + "/Pictures/Winter Postcards 2";
                std::error_code ec; std::filesystem::create_directories(dir, ec);
                std::time_t tt = std::time(nullptr); std::tm tm{}; localtime_r(&tt, &tm);
                char name[128];
                std::snprintf(name, sizeof(name), "WinterPostcards_%04d%02d%02d_%02d%02d%02d.png",
                              tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
                std::vector<uint8_t> rgba;
                if (tr.progress > 0.f) renderer.readbackTransition(tr, rgba);
                else renderer.readback(0, rgba);
                writeImage(utf8ToWstring(dir + "/" + name), renderer.width(), renderer.height(), rgba);
            }

            std::string wt = std::string("Winter Postcards 2 — ") + title(clock.now.card.story) + " [" + styleName(style) + "]";
            if (paused) wt += " (paused)";
            if (wt != titleShown) { SDL_SetWindowTitle(win, wt.c_str()); titleShown = wt; }
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        SDL_GL_DeleteContext(glCtx); SDL_DestroyWindow(win); SDL_Quit();
        return 1;
    }

    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
