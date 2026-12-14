#include "player.hpp"
#include <d2d1helper.h>
#include <algorithm>

namespace wp {

// ---------------------------------------------------------------- preferences
namespace { constexpr wchar_t kPrefs[] = L"Software\\Winter Postcards 2"; }

int loadHold() {
    DWORD v = 0, n = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, kPrefs, L"SceneHold", RRF_RT_REG_DWORD, nullptr, &v, &n) != ERROR_SUCCESS) return -1;
    return (v <= 90 && v % 10 == 0) ? int(v) : -1;
}
bool saveHold(int seconds) {
    if (seconds < 0) {
        LSTATUS e = RegDeleteKeyValueW(HKEY_CURRENT_USER, kPrefs, L"SceneHold");
        return e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    }
    DWORD v = DWORD(seconds);
    return RegSetKeyValueW(HKEY_CURRENT_USER, kPrefs, L"SceneHold", REG_DWORD, &v, sizeof v) == ERROR_SUCCESS;
}
Style loadStyle() {
    DWORD v = 0, n = sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER, kPrefs, L"Style", RRF_RT_REG_DWORD, nullptr, &v, &n) == ERROR_SUCCESS && v == 1 ? Style::Miniature : Style::Storybook;
}
void saveStyle(Style s) { DWORD v = DWORD(int(s)); RegSetKeyValueW(HKEY_CURRENT_USER, kPrefs, L"Style", REG_DWORD, &v, sizeof v); }

uint64_t loadSeenScenes() {
    uint64_t v = 0; DWORD n = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, kPrefs, L"SeenScenes", RRF_RT_REG_QWORD, nullptr, &v, &n) != ERROR_SUCCESS) return 0;
    return v;
}
void saveSeenScenes(uint64_t mask) {
    RegSetKeyValueW(HKEY_CURRENT_USER, kPrefs, L"SeenScenes", REG_QWORD, &mask, sizeof mask);
}

// ---------------------------------------------------------------- preparation
Preparer::Preparer(World& w) : world(w), worker([this] { loop(); }) {}

Preparer::~Preparer() {
    { std::lock_guard<std::mutex> l(m); quit = true; }
    cancel = true; cv.notify_all();
    worker.join();
}

void Preparer::want(const std::vector<PrepJob>& jobs) {
    std::lock_guard<std::mutex> l(m);
    queue.clear();
    for (auto& j : jobs) if (!done.count(j.key) && j.key != running) queue.push_back(j);
    if (!queue.empty()) cv.notify_one();
}

bool Preparer::ready(const std::string& key) { std::lock_guard<std::mutex> l(m); return done.count(key) > 0; }
std::string Preparer::error() { std::lock_guard<std::mutex> l(m); return failure; }

void Preparer::loop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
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
        }
        catch (const std::exception& e) { err = e.what(); ok = true; }  // let the render thread report it
        std::lock_guard<std::mutex> l(m);
        running.clear();
        if (ok) done.insert(j.key);
        if (!err.empty() && failure.empty()) failure = err;
    }
}

// ---------------------------------------------------------------- overlay
void Overlay::init() {
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf()), "D2D1CreateFactory");
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dw.GetAddressOf())), "DWriteCreateFactory");
}

void Overlay::attach(IDXGISwapChain1* swap) {
    detach();
    ComPtr<IDXGISurface> surface;
    if (FAILED(swap->GetBuffer(0, IID_PPV_ARGS(&surface)))) return;
    auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.f, 96.f);
    if (FAILED(d2d->CreateDxgiSurfaceRenderTarget(surface.Get(), &props, &rt))) { rt.Reset(); return; }  // text is optional
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush);
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
}

void Overlay::detach() { brush.Reset(); rt.Reset(); }

IDWriteTextFormat* Overlay::format(float size, bool bold) {
    for (auto& f : fmts) if (f.bold == bold && std::fabs(f.size - size) <= .25f) return f.f.Get();
    if (fmts.size() >= 16) fmts.erase(fmts.begin());
    Format f; f.size = size; f.bold = bold;
    dw->CreateTextFormat(L"Segoe UI", nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f.f);
    if (!f.f) return nullptr;
    f.f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    fmts.push_back(f);
    return fmts.back().f.Get();
}

void Overlay::drawCard(const D2D1_RECT_F& pic, const Content& c) {
    float pw = pic.right - pic.left, ph = pic.bottom - pic.top, a = c.helpAlpha;
    std::wstring keys, what;
    for (auto& [k, d] : c.helpRows) { keys += k; keys += L"\n"; what += d; what += L"\n"; }
    if (!keys.empty()) { keys.pop_back(); what.pop_back(); }
    struct Text { ComPtr<IDWriteTextLayout> l; DWRITE_TEXT_METRICS m{}; };
    auto text = [&](const std::wstring& s, float size, bool bold) {
        Text t;
        if (s.empty()) return t;
        if (auto* f = format(size, bold)) dw->CreateTextLayout(s.c_str(), UINT32(s.size()), f, 8000, 8000, &t.l);
        if (t.l) t.l->GetMetrics(&t.m);
        return t;
    };
    // Measured at the normal size first; a card taller or wider than the picture is laid out again smaller.
    float fs = std::max(12.f, ph * .03f);
    for (int pass = 0; pass < 2; ++pass) {
        float pad = fs * 1.1f, gap = fs * 1.6f;
        Text tp = text(c.helpPrompt, fs * 1.4f, true), tk = text(c.helpPromptKeys, fs, false);
        Text tt = text(c.helpTitle, fs * 1.15f, true), ts = text(c.helpSubtitle, fs * .85f, false);
        Text tl = text(keys, fs, true), tr = text(what, fs, false), tf = text(c.helpFooter, fs * .82f, false);
        float promptH = tp.l ? tp.m.height + (tk.l ? fs * .3f + tk.m.height : 0) + fs * 1.2f : 0;
        float rowsH = tl.l ? fs * .7f + std::max(tl.m.height, tr.m.height) : 0;
        float h = pad + promptH + tt.m.height + (ts.l ? fs * .15f + ts.m.height : 0) + rowsH + (tf.l ? fs * .7f + tf.m.height : 0) + pad;
        float w = std::max({tp.m.width, tk.m.width, tt.m.width, ts.m.width, tl.m.width + gap + tr.m.width, tf.m.width}) + 2 * pad;
        float fit = std::min(ph * .94f / h, pw * .96f / w);
        if (pass == 0 && fit < 1) { fs *= fit; continue; }

        float x = (pic.left + pic.right - w) * .5f, y = (pic.top + pic.bottom - h) * .5f, cy = y + pad;
        brush->SetColor(D2D1::ColorF(.02f, .03f, .06f, .78f * a));
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), fs * .6f, fs * .6f), brush.Get());
        if (tp.l) {
            brush->SetColor(D2D1::ColorF(1, .98f, .94f, a));
            rt->DrawTextLayout({x + (w - tp.m.width) * .5f, cy}, tp.l.Get(), brush.Get());
            cy += tp.m.height;
            if (tk.l) {
                cy += fs * .3f;
                brush->SetColor(D2D1::ColorF(.78f, .88f, 1.f, a));
                rt->DrawTextLayout({x + (w - tk.m.width) * .5f, cy}, tk.l.Get(), brush.Get());
                cy += tk.m.height;
            }
            cy += fs * .6f;
            brush->SetColor(D2D1::ColorF(1, 1, 1, .25f * a));
            rt->DrawLine({x + pad, cy}, {x + w - pad, cy}, brush.Get(), std::max(1.f, fs * .06f));
            cy += fs * .6f;
        }
        brush->SetColor(D2D1::ColorF(1, .9f, .62f, a));
        if (tt.l) rt->DrawTextLayout({x + pad, cy}, tt.l.Get(), brush.Get());
        cy += tt.m.height;
        if (ts.l) {
            cy += fs * .15f;
            brush->SetColor(D2D1::ColorF(.76f, .8f, .88f, a));
            rt->DrawTextLayout({x + pad, cy}, ts.l.Get(), brush.Get());
            cy += ts.m.height;
        }
        if (tl.l) {
            cy += fs * .7f;
            brush->SetColor(D2D1::ColorF(1, .98f, .94f, a));
            rt->DrawTextLayout({x + pad, cy}, tl.l.Get(), brush.Get());
            if (tr.l) rt->DrawTextLayout({x + pad + tl.m.width + gap, cy}, tr.l.Get(), brush.Get());
            cy += std::max(tl.m.height, tr.m.height);
        }
        if (tf.l) {
            cy += fs * .7f;
            brush->SetColor(D2D1::ColorF(.78f, .88f, 1.f, a));
            rt->DrawTextLayout({x + pad, cy}, tf.l.Get(), brush.Get());
        }
        break;
    }
}

void Overlay::draw(const D2D1_RECT_F& pic, const Content& c) {
    if (!rt || !brush) return;
    float ph = pic.bottom - pic.top;
    rt->BeginDraw();
    auto layout = [&](const std::wstring& s, float size, bool bold, DWRITE_TEXT_METRICS& m) {
        ComPtr<IDWriteTextLayout> l;
        dw->CreateTextLayout(s.c_str(), UINT32(s.size()), format(size, bold), 8000, 8000, &l);
        if (l) l->GetMetrics(&m);
        return l;
    };
    if (!c.splash.empty()) {
        float fs = std::max(14.f, ph * .03f); DWRITE_TEXT_METRICS m{};
        auto l = layout(c.splash, fs, false, m);
        brush->SetColor(D2D1::ColorF(.92f, .9f, .86f, 1));
        if (l) rt->DrawTextLayout({(pic.left + pic.right - m.width) * .5f, (pic.top + pic.bottom - m.height) * .5f}, l.Get(), brush.Get());
    }
    if (!c.label.empty() && c.labelAlpha > 0) {
        float fs = std::max(13.f, ph * .032f), pad = fs * .55f; DWRITE_TEXT_METRICS m{};
        auto l = layout(c.label, fs, true, m);
        float x = pic.left + fs * .9f, y = pic.bottom - fs * .9f - m.height - 2 * pad;
        brush->SetColor(D2D1::ColorF(0, 0, 0, .5f * c.labelAlpha));
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + m.width + 2 * pad, y + m.height + 2 * pad), pad, pad), brush.Get());
        brush->SetColor(D2D1::ColorF(1, .98f, .94f, c.labelAlpha));
        if (l) rt->DrawTextLayout({x + pad, y + pad}, l.Get(), brush.Get());
    }
    if (c.helpAlpha > 0) drawCard(pic, c);
    if (!c.stats.empty()) {
        float fs = std::max(11.f, ph * .022f), pad = fs * .4f; DWRITE_TEXT_METRICS m{};
        auto l = layout(c.stats, fs, false, m);
        float x = pic.left + fs * .6f, y = pic.top + fs * .6f;
        brush->SetColor(D2D1::ColorF(0, 0, 0, .5f));
        rt->FillRectangle(D2D1::RectF(x, y, x + m.width + 2 * pad, y + m.height + 2 * pad), brush.Get());
        brush->SetColor(D2D1::ColorF(.85f, 1, .85f, 1));
        if (l) rt->DrawTextLayout({x + pad, y + pad}, l.Get(), brush.Get());
    }
    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) detach();
}

// ---------------------------------------------------------------- GPU timer
void GpuTimer::init(ID3D11Device* dev) {
    for (auto& s : slots) {
        D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; check(dev->CreateQuery(&d, &s.dj), "timer query");
        d.Query = D3D11_QUERY_TIMESTAMP; check(dev->CreateQuery(&d, &s.a), "timer query"); check(dev->CreateQuery(&d, &s.b), "timer query");
    }
}
void GpuTimer::begin(ID3D11DeviceContext* c) {
    Slot& s = slots[cur];
    if (s.pending || !s.dj) return;  // all slots in flight: skip timing this frame
    c->Begin(s.dj.Get()); c->End(s.a.Get()); s.open = true;
}
void GpuTimer::end(ID3D11DeviceContext* c, int cards) {
    Slot& s = slots[cur];
    if (!s.open) return;
    c->End(s.b.Get()); c->End(s.dj.Get()); s.open = false; s.pending = true; s.cards = cards;
    cur = (cur + 1) % 4;
}
bool GpuTimer::poll(ID3D11DeviceContext* c, double& ms, int& cards) {
    Slot& s = slots[oldest];
    if (!s.pending) return false;
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{}; UINT64 a = 0, b = 0;
    if (c->GetData(s.dj.Get(), &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
    if (c->GetData(s.a.Get(), &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
    if (c->GetData(s.b.Get(), &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
    s.pending = false; oldest = (oldest + 1) % 4;
    if (dj.Disjoint || !dj.Frequency || b < a) return false;
    ms = double(b - a) * 1e3 / double(dj.Frequency); cards = s.cards;
    return true;
}

} // namespace wp
