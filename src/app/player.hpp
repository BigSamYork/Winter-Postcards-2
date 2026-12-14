#pragma once
// Player building blocks: background card preparation, Direct2D text overlay,
// asynchronous GPU frame timing and saved preferences.
#include "../render/renderer.hpp"
#include "../world/world.hpp"
#include <d2d1.h>
#include <dwrite.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace wp {

// ---------------------------------------------------------------- preferences (HKCU)
int loadHold();            // -1 original timing, 0 = 60-120 s, 10..90 s
bool saveHold(int seconds);
Style loadStyle();
void saveStyle(Style s);
uint64_t loadSeenScenes();
void saveSeenScenes(uint64_t mask);

// ---------------------------------------------------------------- background preparation
// Builds sets and actor meshes for upcoming cards on one thread (mesh builds fan out to the
// Library's worker pool), so the render thread never waits on geometry.
struct PrepJob {
    std::string key; PostcardIn in; double from = 0, to = 0;
    bool isWipe = false; Transition wipeId = Transition::Crossfade; uint32_t wipeSeed = 0;
};

class Preparer {
public:
    explicit Preparer(World& w);
    ~Preparer();
    // Replaces the pending wish list (highest priority first). Finished jobs are remembered.
    void want(const std::vector<PrepJob>& jobs);
    bool ready(const std::string& key);
    std::string error();
private:
    void loop();
    World& world;
    std::mutex m; std::condition_variable cv;
    std::deque<PrepJob> queue; std::set<std::string> done; std::string running, failure;
    std::atomic<bool> cancel{false}; bool quit = false;
    std::thread worker;
};

// ---------------------------------------------------------------- text overlay
class Overlay {
public:
    void init();
    void attach(IDXGISwapChain1* swap);  // after every (re)size of the swap chain
    void detach();
    struct Content {
        std::wstring label; float labelAlpha = 0;   // bottom-left caption
        // Centred card (help, quit question): prompt and its answer keys on top, then title, subtitle,
        // two columns of rows and a footer. Shrinks to fit the picture.
        float helpAlpha = 0;
        std::wstring helpPrompt, helpPromptKeys, helpTitle, helpSubtitle, helpFooter;
        std::vector<std::pair<std::wstring, std::wstring>> helpRows;
        std::wstring splash;                        // centred (start-up)
        std::wstring stats;                         // top-left diagnostics (F2)
    };
    void draw(const D2D1_RECT_F& picture, const Content& c);
private:
    IDWriteTextFormat* format(float size, bool bold);
    void drawCard(const D2D1_RECT_F& picture, const Content& c);
    ComPtr<ID2D1Factory> d2d; ComPtr<IDWriteFactory> dw;
    ComPtr<ID2D1RenderTarget> rt; ComPtr<ID2D1SolidColorBrush> brush;
    struct Format { ComPtr<IDWriteTextFormat> f; float size = 0; bool bold = false; };
    std::vector<Format> fmts;
};

// ---------------------------------------------------------------- GPU timing (non-blocking)
class GpuTimer {
public:
    void init(ID3D11Device* dev);
    void begin(ID3D11DeviceContext* c);
    void end(ID3D11DeviceContext* c, int cards);
    // Returns true and the frame's GPU milliseconds / postcards rendered when a result is available.
    bool poll(ID3D11DeviceContext* c, double& ms, int& cards);
private:
    struct Slot { ComPtr<ID3D11Query> dj, a, b; bool pending = false, open = false; int cards = 0; };
    Slot slots[4]; int cur = 0, oldest = 0;
};

} // namespace wp
