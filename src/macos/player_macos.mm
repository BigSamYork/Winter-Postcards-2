// Native macOS Cocoa + MetalKit player for Winter Postcards 2.
// Full parity with Windows player: Storybook/Miniature live dissolve, all 43 postcards & 17 transitions,
// background Preparer thread, NSUserDefaults persistence, keyboard & menu controls, HUD overlay, F12 screenshots,
// plus headless `--shot <out.png> <story> <plate> <time> [seed] [style]` mode for CI verification.
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>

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

// ------------------------------------------------------------------ NSUserDefaults preferences
int loadHold() {
    NSUserDefaults* d = [NSUserDefaults standardUserDefaults];
    if (![d objectForKey:@"SceneHold"]) return -1;
    NSInteger v = [d integerForKey:@"SceneHold"];
    return (v >= 0 && v <= 90 && v % 10 == 0) ? int(v) : -1;
}
void saveHold(int seconds) {
    NSUserDefaults* d = [NSUserDefaults standardUserDefaults];
    if (seconds < 0) [d removeObjectForKey:@"SceneHold"];
    else [d setInteger:seconds forKey:@"SceneHold"];
    [d synchronize];
}
Style loadStyle() {
    NSInteger v = [[NSUserDefaults standardUserDefaults] integerForKey:@"Style"];
    return v == 1 ? Style::Miniature : Style::Storybook;
}
void saveStyle(Style s) {
    NSUserDefaults* d = [NSUserDefaults standardUserDefaults];
    [d setInteger:int(s) forKey:@"Style"];
    [d synchronize];
}
uint64_t loadSeenScenes() {
    NSNumber* n = [[NSUserDefaults standardUserDefaults] objectForKey:@"SeenScenes"];
    return n ? [n unsignedLongLongValue] : 0ull;
}
void saveSeenScenes(uint64_t mask) {
    NSUserDefaults* d = [NSUserDefaults standardUserDefaults];
    [d setObject:[NSNumber numberWithUnsignedLongLong:mask] forKey:@"SeenScenes"];
    [d synchronize];
}

// ------------------------------------------------------------------ Background Preparer
struct PrepJob {
    std::string key; PostcardIn in; double from = 0, to = 0;
    bool isWipe = false; Transition wipeId = Transition::Crossfade; uint32_t wipeSeed = 0;
};

class MacPreparer {
public:
    explicit MacPreparer(World& w) : world(w), worker([this] { loop(); }) {}
    ~MacPreparer() {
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
    bool fullscreen = false;
    bool garage = false;
    bool hasStyle = false; Style style = Style::Storybook;
    bool hasSeed = false; uint32_t seed = 0;
    bool hasCard = false; Story story = Story::Quiet; int plate = 2;
    bool shotMode = false;
    std::string shotPath;
    double shotTime = 10.0;
};

LaunchOpts parseArgs(int argc, const char** argv) {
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

int runHeadlessShot(const LaunchOpts& o) {
    Gpu gpu;
    gpu.create(false);
    Renderer renderer;
    renderer.init(gpu, 1280, 600, 4);
    Library lib(gpu);
    World world(gpu, lib);
    PostcardIn in;
    in.story = int(o.story);
    in.plate = o.plate;
    in.time = o.shotTime;
    in.seed = o.hasSeed ? o.seed : 1u;
    in.style = o.hasStyle ? o.style : Style::Storybook;
    in.evening = o.shotTime;
    in.showKey = in.seed;
    world.prepare(in, std::max(0.0, o.shotTime - 1.0), o.shotTime + 1.0);
    FrameDesc f;
    world.compose(f, in);
    renderer.render(f, 0, 0);
    std::vector<uint8_t> rgba;
    renderer.readback(0, rgba);
    writeImage(utf8ToWstring(o.shotPath), renderer.width(), renderer.height(), rgba);
    std::printf("Rendered %s (%dx%d)\n", o.shotPath.c_str(), renderer.width(), renderer.height());
    return 0;
}

struct ShowEngine {
    LaunchOpts opts;
    Gpu gpu;
    std::unique_ptr<Library> lib;
    std::unique_ptr<World> world;
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<JourneyClock> clock;
    std::unique_ptr<MacPreparer> prep;

    Style style = Style::Storybook, targetStyle = Style::Storybook, fromStyle = Style::Storybook;
    Quality quality = Quality::Medium;
    bool garage = false, paused = false, started = false, outgoingFrozen = false;
    bool showStats = false, snapRequested = false, trackSeen = false;
    uint64_t shownMask = 0; uint32_t lastRecordedVisit = ~0u;
    int helpPage = 0;       // 0 closed, 1 keys, 2 revision history
    bool quitAsk = false;   // "Are you sure you want to quit?" (Esc), shown with the help
    bool pendingCue = false, pendingCut = false;
    double styleFade = -1.0, fps = 0.0;
    uint32_t frameIndex = 0;
    std::string plannedKeys, label;
    Clock::time_point last = Clock::now(), labelAt = Clock::now(), helpAt = Clock::now();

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

    void init(const LaunchOpts& o) {
        opts = o;
        garage = o.garage;
        gpu.create(false);
        renderer = std::make_unique<Renderer>();
        renderer->init(gpu, 1280, 600, 4);
        lib = std::make_unique<Library>(gpu);
        world = std::make_unique<World>(gpu, *lib);
        uint32_t seed = o.hasSeed ? o.seed : std::random_device{}();
        trackSeen = !o.hasSeed && !o.hasCard;
        shownMask = trackSeen ? loadSeenScenes() : 0;
        clock = std::make_unique<JourneyClock>(seed, shownMask);
        clock->settingSeconds = loadHold();
        if (o.hasCard) clock->force(o.story, o.plate, seed);
        style = targetStyle = o.hasStyle ? o.style : loadStyle();
        prep = std::make_unique<MacPreparer>(*world);
        last = Clock::now();
    }

    static std::string cardKey(const Playing& p, Style s) {
        return std::to_string(int(p.card.story)) + "/" + std::to_string(p.card.plate) + "/" + std::to_string(p.card.seed) + "/" + std::to_string(int(s));
    }
    static std::string wipeKey(const FadePlan& fp, Style s) {
        return "wipe/" + std::to_string(int(fp.id)) + "/" + std::to_string(fp.seed) + "/" + std::to_string(int(s));
    }
    PostcardIn postcard(const Playing& p, Style s) const {
        PostcardIn in;
        in.story = int(p.card.story); in.plate = p.card.plate; in.time = p.clock; in.seed = p.card.seed;
        in.bearStart = p.bearStart; in.yetiStart = p.yetiStart; in.evening = clock->weather; in.showKey = clock->key;
        in.style = s; in.quality = quality; in.frameIndex = frameIndex;
        return in;
    }
    PrepJob job(const Playing& p, Style s) const {
        PrepJob j; j.key = cardKey(p, s); j.in = postcard(p, s); j.from = p.clock;
        j.to = p.card.story == Story::Elves ? std::max(p.clock, kElfFarewell) + 5 : p.clock + 135;
        return j;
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
        else {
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
    bool cardReady(const Playing& p, Style s) { return prep->ready(cardKey(p, s)); }
    bool wipeReady(const FadePlan& fp, Style s) { return !isActorWipe(fp.id) || prep->ready(wipeKey(fp, s)); }
    static double secondsSince(Clock::time_point since) { return std::chrono::duration<double>(Clock::now() - since).count(); }
    void say(std::string s) { label = std::move(s); labelAt = Clock::now(); }

    void update(double dt) {
        NextCue next = peekNext();
        plan(next);
        auto err = prep->error();
        if (!err.empty()) throw std::runtime_error(err);
        if (!started) {
            if (!cardReady(clock->now, style)) return;
            started = true; last = Clock::now();
            lastRecordedVisit = clock->visit;
            recordCurrentScene();
        }
        bool nextReady = cardReady(next.incoming, style) && wipeReady(next.fade, style);
        if (pendingCut && (clock->fading || nextReady)) { clock->cut(); pendingCut = false; styleFade = -1; }
        if (pendingCue && nextReady) { clock->cue(); pendingCue = false; }
        if (targetStyle != style && cardReady(clock->now, targetStyle) &&
            (!clock->fading || (cardReady(clock->incoming, targetStyle) && wipeReady(clock->fade, targetStyle)))) {
            fromStyle = style; style = targetStyle; styleFade = clock->fading ? -1 : 0; outgoingFrozen = false;
            saveStyle(style); say(styleName(style));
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

    void saveScreenshot(const TransitionParams& tr) {
        @autoreleasepool {
            NSString* pics = [NSSearchPathForDirectoriesInDomains(NSPicturesDirectory, NSUserDomainMask, YES) firstObject];
            if (!pics) pics = NSHomeDirectory();
            NSString* dir = [pics stringByAppendingPathComponent:@"Winter Postcards 2"];
            [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
            std::time_t now = std::time(nullptr);
            std::tm tm{}; localtime_r(&now, &tm);
            char name[128];
            std::snprintf(name, sizeof(name), "WinterPostcards_%04d%02d%02d_%02d%02d%02d.png",
                          tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
            NSString* full = [dir stringByAppendingPathComponent:[NSString stringWithUTF8String:name]];
            std::vector<uint8_t> rgba;
            if (tr.progress > 0.f) renderer->readbackTransition(tr, rgba);
            else renderer->readback(0, rgba);
            writeImage(utf8ToWstring(std::string([full UTF8String])), renderer->width(), renderer->height(), rgba);
            say("Saved " + std::string(name));
        }
    }

    void renderFrame(id<MTLTexture> drawableTex, id<CAMetalDrawable> drawable, int backW, int backH) {
        auto now = Clock::now();
        double dt = std::min(0.1, std::chrono::duration<double>(now - last).count());
        last = now;
        if (dt > 0) fps = fps <= 0 ? 1.0 / dt : fps + (1.0 / dt - fps) * .05;
        if ((helpPage || quitAsk) && secondsSince(helpAt) > 60) closeCard();  // closes by itself after a minute without keys

        update(dt);

        float g = garage ? 800.f : 600.f;
        float sc = std::min(backW / 1280.f, backH / g);
        int pw = std::max(1, int(std::floor(1280.f * sc)));
        int ph = std::max(1, int(std::floor(600.f * sc)));
        int px = int(std::floor((backW - pw) * .5f));
        int py = int(std::floor((backH - g * sc) * .5f + (garage ? 200.f * sc : 0.f)));

        int rw = std::clamp(pw & ~1, 640, 2560);
        int rh = int(std::lround(rw * 600.0 / 1280.0));
        if (rw != renderer->width() || rh != renderer->height()) renderer->resize(rw, rh);

        TransitionParams tr;
        tr.id = -1; tr.style = style; tr.time = float(std::fmod(clock->weather, 3600.0));

        if (!started) {
            id<MTLCommandQueue> q = (__bridge id<MTLCommandQueue>)gpu.queue;
            id<MTLCommandBuffer> cmd = [q commandBuffer];
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            rpd.colorAttachments[0].texture = drawableTex;
            rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
            rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
            rpd.colorAttachments[0].clearColor = MTLClearColorMake(0.02, 0.03, 0.06, 1.0);
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc endEncoding];
            [cmd presentDrawable:drawable];
            [cmd commit];
            return;
        }

        RenderReuse outReuse = RenderReuse::None;
        if (clock->fading) {
            float p = clamp(float(clock->phase / JourneyClock::fadeSeconds), 0.f, 1.f);
            if (p > 0.6f) { outReuse = outgoingFrozen ? RenderReuse::Frozen : RenderReuse::Capture; outgoingFrozen = true; }
            else outgoingFrozen = false;
        } else outgoingFrozen = false;

        {
            FrameDesc f; world->compose(f, postcard(clock->now, styleFade >= 0 ? fromStyle : style));
            renderer->render(f, 0, frameIndex, outReuse);
        }
        if (clock->fading) {
            FrameDesc f; world->compose(f, postcard(clock->incoming, style));
            renderer->render(f, 1, frameIndex);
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
            FrameDesc f; world->compose(f, postcard(clock->now, style));
            renderer->render(f, 1, frameIndex);
            tr.id = -1;
            tr.progress = clamp(float(styleFade / .8), 0.f, 1.f);
        }

        renderer->present((__bridge GpuTextureHandle)drawableTex, (__bridge void*)drawable, px, py, pw, ph, tr);
        if (!paused) frameIndex++;
        if (snapRequested) { snapRequested = false; saveScreenshot(tr); }
    }

    std::string hudString() const {
        if (!started && !quitAsk) return "Winter Postcards 2  •  preparing the first postcard…";
        if (helpPage) {
            std::string s;
            if (quitAsk) s += std::string(help::kQuitQuestion) + "\nY or Return: quit      N or Esc: keep watching\n\n";
            s += helpPage == 1 ? std::string("Winter Postcards 2  •  ") + styleName(style) : std::string("Revision history");
            s += std::string("\nVersion ") + help::kVersion + "\n\n";
            if (helpPage == 1) {
                for (auto& k : help::kKeys) s += std::string(k.keys) + "   " + k.what + "\n";
                s += quitAsk ? "\nH: revision history" : "\nPage 1 of 2  •  H: revision history";
            } else {
                for (auto& r : help::kHistory) s += std::string(r.when) + "   " + r.what + "\n";
                s += quitAsk ? "\nH: keys  •  The full history is CHANGELOG.md" : "\nPage 2 of 2  •  H: close  •  The full history is CHANGELOG.md";
            }
            return s;
        }
        if (showStats) {
            char buf[256]; auto& n = clock->now;
            std::snprintf(buf, sizeof(buf), "%.0f fps  •  %dx%d  •  story %d plate %d seed %u  t %.1fs  hold %.0f/%.0fs",
                          fps, renderer->width(), renderer->height(), int(n.card.story), n.card.plate, n.card.seed,
                          n.clock, n.holdAge, clock->hold());
            return buf;
        }
        if (targetStyle != style) return std::string("Preparing ") + styleName(targetStyle) + "…";
        if (pendingCue || pendingCut) return "Preparing the next postcard…";
        double age = secondsSince(labelAt);
        if (!label.empty() && age < 3.0) return label;
        if (paused) return "Paused";
        return "";
    }

    std::string windowTitle() const {
        std::string t = std::string("Winter Postcards 2 — ") + title(clock->now.card.story) + " [" + styleName(style) + "]";
        if (clock->fading) t += std::string(" (") + transitionName(clock->fade.id) + ")";
        if (paused) t += " (paused)";
        return t;
    }

    void toggleStyle() {
        targetStyle = (targetStyle == Style::Storybook) ? Style::Miniature : Style::Storybook;
    }
    void selectQuality(Quality q) {
        quality = q;
        renderer->setQuality(q);
        plannedKeys.clear();
        outgoingFrozen = false;
        say(std::string("Graphics: ") + qualityName(q));
    }
    void cycleQuality() { selectQuality(Quality((int(quality) + 1) % 3)); }
    void nextFade() { pendingCue = true; }
    void nextCut() { pendingCut = true; }
    void togglePause() { paused = !paused; say(paused ? "Paused" : "Resumed"); }
    void callBears() { clock->call(Story::Bears); say("Polar bears called"); }
    void callYeti() { clock->call(Story::Yeti); say("Yeti called"); }
    void setHold(int sec) {
        clock->settingSeconds = sec; saveHold(sec);
        if (sec < 0) say("Original timing");
        else if (sec == 0) say("Hold 60–120 s");
        else say("Hold " + std::to_string(sec) + " s");
    }
    void toggleGarage() { garage = !garage; say(garage ? "Garage framing" : "Standard framing"); }
    void nextHelpPage() { helpPage = quitAsk ? (helpPage == 1 ? 2 : 1) : (helpPage + 1) % 3; helpAt = Clock::now(); }
    void askQuit() { quitAsk = true; helpPage = 1; helpAt = Clock::now(); }
    void closeCard() { quitAsk = false; helpPage = 0; }
    void toggleStats() { showStats = !showStats; }
    void requestSnap() { snapRequested = true; }
};

} // namespace
} // namespace wp

// ------------------------------------------------------------------ Cocoa View & AppDelegate
@interface WPView : MTKView
@property (nonatomic, assign) wp::ShowEngine* engine;
@property (nonatomic, strong) NSTextField* hudLabel;
@end

@implementation WPView
- (BOOL)acceptsFirstResponder { return YES; }

- (void)keyDown:(NSEvent*)event {
    if (!self.engine) return;
    unsigned short kc = [event keyCode];
    NSString* chars = [[event charactersIgnoringModifiers] lowercaseString];
    unichar ch = [chars length] > 0 ? [chars characterAtIndex:0] : 0;

    if (self.engine->quitAsk) {                                       // the quit question takes every key
        if (ch == 'y' || kc == 36 || kc == 76) { [NSApp terminate:nil]; return; }   // Y / Return / Enter
        self.engine->helpAt = wp::Clock::now();
        if (ch == 'n' || kc == 53) self.engine->closeCard();          // N / Esc
        else if (ch == 'h' || ch == '?' || kc == 122) self.engine->nextHelpPage();
        return;
    }
    if (kc == 53) { self.engine->askQuit(); return; }                // Esc
    if (kc == 124 || ch == ' ') { self.engine->nextFade(); return; }  // Right / Space
    if (kc == 121 || ch == 'n') { self.engine->nextCut(); return; }   // PageDown / N
    if (kc == 122 || ch == 'h' || ch == '?') { self.engine->nextHelpPage(); return; } // F1 / H
    if (kc == 120) { self.engine->toggleStats(); return; }            // F2
    if (kc == 111) { self.engine->requestSnap(); return; }            // F12
    if (kc == 103) { [[self window] toggleFullScreen:nil]; return; }  // F11

    switch (ch) {
        case 's': self.engine->toggleStyle(); break;
        case 'q': self.engine->cycleQuality(); break;
        case 'l': self.engine->selectQuality(wp::Quality::Low); break;
        case 'm': self.engine->selectQuality(wp::Quality::Medium); break;
        case 'u': self.engine->selectQuality(wp::Quality::High); break;
        case 'p': self.engine->togglePause(); break;
        case 'b': self.engine->callBears(); break;
        case 'y': self.engine->callYeti(); break;
        case 'g': self.engine->toggleGarage(); break;
        case 'f': [[self window] toggleFullScreen:nil]; break;
        case 'a': self.engine->setHold(-1); break;
        case '0': self.engine->setHold(0); break;
        default:
            if (ch >= '1' && ch <= '9') self.engine->setHold((ch - '0') * 10);
            else [super keyDown:event];
            break;
    }
}
@end

@interface WPAppDelegate : NSObject <NSApplicationDelegate, MTKViewDelegate>
@property (nonatomic, strong) NSWindow* window;
@property (nonatomic, strong) WPView* view;
@property (nonatomic, assign) wp::ShowEngine* engine;
@property (nonatomic, assign) wp::LaunchOpts opts;
@end

@implementation WPAppDelegate

- (void)buildMenu {
    NSMenu* mainMenu = [[NSMenu alloc] init];
    NSMenuItem* appItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:appItem];
    NSMenu* appMenu = [[NSMenu alloc] init];
    [appMenu addItemWithTitle:@"About Winter Postcards 2" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"Quit Winter Postcards 2" action:@selector(terminate:) keyEquivalent:@"q"];
    [appItem setSubmenu:appMenu];

    NSMenuItem* viewItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:viewItem];
    NSMenu* viewMenu = [[NSMenu alloc] initWithTitle:@"Show"];
    [viewMenu addItemWithTitle:@"Switch Art Style (S)" action:@selector(menuStyle:) keyEquivalent:@"s"];
    [viewMenu addItemWithTitle:@"Next Postcard (Space)" action:@selector(menuNext:) keyEquivalent:@""];
    [viewMenu addItemWithTitle:@"Pause / Resume (P)" action:@selector(menuPause:) keyEquivalent:@"p"];
    [viewMenu addItemWithTitle:@"Save Screenshot (F12)" action:@selector(menuSnap:) keyEquivalent:@""];
    [viewMenu addItem:[NSMenuItem separatorItem]];
    [viewMenu addItemWithTitle:@"Toggle Full Screen (F)" action:@selector(menuFullscreen:) keyEquivalent:@"f"];
    [viewMenu addItemWithTitle:@"Show Keyboard Controls (H)" action:@selector(menuHelp:) keyEquivalent:@"h"];
    [viewItem setSubmenu:viewMenu];

    [NSApp setMainMenu:mainMenu];
}

- (void)menuStyle:(id)sender { (void)sender; if (self.engine) self.engine->toggleStyle(); }
- (void)menuNext:(id)sender { (void)sender; if (self.engine) self.engine->nextFade(); }
- (void)menuPause:(id)sender { (void)sender; if (self.engine) self.engine->togglePause(); }
- (void)menuSnap:(id)sender { (void)sender; if (self.engine) self.engine->requestSnap(); }
- (void)menuFullscreen:(id)sender { (void)sender; [self.window toggleFullScreen:nil]; }
- (void)menuHelp:(id)sender { (void)sender; if (self.engine) self.engine->nextHelpPage(); }

- (void)applicationDidFinishLaunching:(NSNotification*)note {
    (void)note;
    [self buildMenu];
    try {
        self.engine = new wp::ShowEngine();
        self.engine->init(self.opts);
    } catch (const std::exception& e) {
        NSAlert* alert = [[NSAlert alloc] init];
        [alert setMessageText:@"Winter Postcards 2 failed to start"];
        [alert setInformativeText:[NSString stringWithUTF8String:e.what()]];
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }

    NSRect frame = NSMakeRect(0, 0, 1280, 600);
    NSWindowStyleMask mask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    self.window = [[NSWindow alloc] initWithContentRect:frame styleMask:mask backing:NSBackingStoreBuffered defer:NO];
    [self.window setTitle:@"Winter Postcards 2"];
    [self.window setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];
    [self.window setBackgroundColor:[NSColor blackColor]];
    [self.window center];

    id<MTLDevice> dev = (__bridge id<MTLDevice>)self.engine->gpu.device;
    self.view = [[WPView alloc] initWithFrame:frame device:dev];
    self.view.engine = self.engine;
    self.view.delegate = self;
    self.view.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    self.view.framebufferOnly = YES;
    self.view.preferredFramesPerSecond = 60;
    self.view.clearColor = MTLClearColorMake(0, 0, 0, 1);

    // Subtle HUD text overlay for captions, splash, help, and F2 stats.
    NSTextField* hud = [NSTextField labelWithString:@""];
    hud.translatesAutoresizingMaskIntoConstraints = NO;
    hud.textColor = [NSColor colorWithWhite:0.96 alpha:0.94];
    hud.backgroundColor = [NSColor colorWithWhite:0.0 alpha:0.55];
    hud.drawsBackground = YES;
    hud.font = [NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    hud.lineBreakMode = NSLineBreakByWordWrapping;
    hud.maximumNumberOfLines = 0;  // the help and revision history run to ~20 lines
    hud.hidden = YES;
    [self.view addSubview:hud];
    [NSLayoutConstraint activateConstraints:@[
        [hud.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor constant:16],
        [hud.bottomAnchor constraintEqualToAnchor:self.view.bottomAnchor constant:-14],
        [hud.trailingAnchor constraintLessThanOrEqualToAnchor:self.view.trailingAnchor constant:-16],
    ]];
    self.view.hudLabel = hud;

    [self.window setContentView:self.view];
    [self.window makeKeyAndOrderFront:nil];
    [self.window makeFirstResponder:self.view];
    [NSApp activateIgnoringOtherApps:YES];
    if (self.opts.fullscreen) [self.window toggleFullScreen:nil];
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size { (void)view; (void)size; }

- (void)drawInMTKView:(MTKView*)view {
    if (!self.engine) return;
    id<CAMetalDrawable> drawable = [view currentDrawable];
    if (!drawable) return;
    CGSize ds = view.drawableSize;
    int bw = std::max(1, int(ds.width)), bh = std::max(1, int(ds.height));
    try {
        self.engine->renderFrame(drawable.texture, drawable, bw, bh);
    } catch (const std::exception& e) {
        NSLog(@"Winter Postcards 2 render error: %s", e.what());
        [NSApp terminate:nil];
        return;
    }
    std::string hudStr = self.engine->hudString();
    if (hudStr.empty()) {
        self.view.hudLabel.hidden = YES;
    } else {
        self.view.hudLabel.stringValue = [NSString stringWithUTF8String:hudStr.c_str()];
        self.view.hudLabel.hidden = NO;
    }
    std::string wt = self.engine->windowTitle();
    NSString* nsTitle = [NSString stringWithUTF8String:wt.c_str()];
    if (![[self.window title] isEqualToString:nsTitle]) [self.window setTitle:nsTitle];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender { (void)sender; return YES; }

- (void)applicationWillTerminate:(NSNotification*)note {
    (void)note;
    if (self.engine) {
        delete self.engine;
        self.engine = nullptr;
    }
}
@end

int main(int argc, const char** argv) {
    @autoreleasepool {
        wp::LaunchOpts opts = wp::parseArgs(argc, argv);
        if (opts.shotMode) {
            try { return wp::runHeadlessShot(opts); }
            catch (const std::exception& e) { std::fprintf(stderr, "Error: %s\n", e.what()); return 1; }
        }
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        WPAppDelegate* del = [[WPAppDelegate alloc] init];
        del.opts = opts;
        [NSApp setDelegate:del];
        [NSApp run];
    }
    return 0;
}
