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
    auto& f = fmt[bold]; float& s = fmtSize[bold];
    if (!f || std::fabs(s - size) > .25f) {
        f.Reset(); s = size;
        dw->CreateTextFormat(L"Segoe UI", nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                             DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
        if (f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    return f.Get();
}

namespace {
const std::pair<const wchar_t*, const wchar_t*> kHelp[] = {
    {L"S", L"Switch style: Storybook 3D / Stop-Motion Miniature"},
    {L"Q, L / M / H", L"Graphics fidelity: cycle, Low, Medium, High"},
    {L"Right, Space", L"Fade to the next postcard"},
    {L"N, Page Down", L"Cut to the next postcard"},
    {L"P, Pause", L"Pause / resume"},
    {L"B, Y", L"Call the polar bears / the yeti"},
    {L"1-9, 0, A", L"Scene hold 10-90 s, 60-120 s, original timing"},
    {L"G", L"Garage framing"},
    {L"F, F11", L"Full screen / window"},
    {L"F12", L"Save a picture"},
    {L"F1", L"Show or hide these keys"},
    {L"F2", L"Frame rate and render resolution"},
    {L"Esc", L"Exit"}};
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
    if (c.helpAlpha > 0) {
        float fs = std::max(12.f, ph * .03f), pad = fs * 1.1f, gap = fs * 1.6f;
        std::wstring keys, what;
        for (auto& [k, d] : kHelp) { keys += k; keys += L"\n"; what += d; what += L"\n"; }
        keys.pop_back(); what.pop_back();
        DWRITE_TEXT_METRICS mt{}, mk{}, mw{}, mf{};
        auto lt = layout(c.helpTitle, fs * 1.15f, true, mt), lk = layout(keys, fs, true, mk), lw = layout(what, fs, false, mw);
        ComPtr<IDWriteTextLayout> lf;
        if (!c.helpFooter.empty()) lf = layout(c.helpFooter, fs * .82f, false, mf);
        float footH = lf ? fs * .6f + mf.height : 0.f;
        float w = std::max({mt.width, mk.width + gap + mw.width, mf.width}) + 2 * pad, h = mt.height + fs * .7f + std::max(mk.height, mw.height) + footH + 2 * pad;
        float x = (pic.left + pic.right - w) * .5f, y = (pic.top + pic.bottom - h) * .5f;
        brush->SetColor(D2D1::ColorF(.02f, .03f, .06f, .72f * c.helpAlpha));
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), fs * .6f, fs * .6f), brush.Get());
        brush->SetColor(D2D1::ColorF(1, .9f, .62f, c.helpAlpha));
        if (lt) rt->DrawTextLayout({x + pad, y + pad}, lt.Get(), brush.Get());
        float ty = y + pad + mt.height + fs * .7f;
        brush->SetColor(D2D1::ColorF(1, .98f, .94f, c.helpAlpha));
        if (lk) rt->DrawTextLayout({x + pad, ty}, lk.Get(), brush.Get());
        if (lw) rt->DrawTextLayout({x + pad + mk.width + gap, ty}, lw.Get(), brush.Get());
        if (lf) {
            brush->SetColor(D2D1::ColorF(.78f, .88f, 1.f, c.helpAlpha));
            rt->DrawTextLayout({x + pad, ty + std::max(mk.height, mw.height) + fs * .6f}, lf.Get(), brush.Get());
        }
    }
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
