#include "backdrop.hpp"
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace wp {

namespace {
// Backdrop names by id (1-based): textures/backdrops/<name>_c.jpg and _m.jpg, RCDATA 500 + id and 600 + id.
const char* const kBackdrops[] = {
    nullptr,
    "mcdonald",      // 1  plate 22: Lake McDonald and the range, GlacierNPS, public domain
    "arctic",        // 2  plate 23: clouds and pack ice on the Chukchi Sea, USFWS Alaska, public domain
    "yellowstone",   // 3  plate 1: the Lower Falls from Lookout Point in snow, YellowstoneNPS, public domain
    "zion",          // 4  plates 6-9, 15: the Towers of the Virgin in spring snow, Zion NP, public domain
    "trempealeau",   // 5  plate 21: the Mississippi and the Minnesota bluffs from the Trempealeau refuge (USFWS), made taller
    "zion_overlook", // 6  plate 5: The Towers in Snow, ZionNPS, public domain (moonlit canyon walls over black night)
    "grand_canyon",  // 7  plate 16: Grand Canyon winter-solstice sunset, Grand Canyon NPS, public domain
    "joshua_tree",   // 8  plate 18: Sunset in Joshua Tree, Unsplash CC0
    "death_valley",  // 9  plate 19: Mesquite Flat / Death Valley desert range at dusk, CC0
    "rainier_peak",  // 10 plates 11, 25: Mount Rainier in Winter, NPS, public domain
    "robson_ridge",  // 11 plates 2, 29, 24, 17: Mount Robson snowy alpine massif, Unsplash CC0
    "superior_shore",// 12 plates 14, 20: Pictured Rocks Lake Superior headland, Public domain
    "alpine_crest",  // 13 plates 4, 26, 10, 28, 31, 13, 30: snowy alpine crest above winter pines, Unsplash CC0
    "lighthouse_wp1",// 14 plate 14: Split Rock Lighthouse & cliff cutout from Winter Postcards 1 (BigSamYork, MIT)
    "winter_wonderland",// 15 plate 33: Frozen winter forest window view for Santa's Workshop (Unsplash CC0)
};

struct Image { UINT w = 0, h = 0; std::vector<uint8_t> rgba; };

bool decode(const void* data, size_t bytes, Image& out) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);   // background preparation threads may not have COM yet
    ComPtr<IWICImagingFactory> f;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return false;
    ComPtr<IWICStream> s;
    if (FAILED(f->CreateStream(&s)) || FAILED(s->InitializeFromMemory((BYTE*)data, DWORD(bytes)))) return false;
    ComPtr<IWICBitmapDecoder> d;
    if (FAILED(f->CreateDecoderFromStream(s.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d))) return false;
    ComPtr<IWICBitmapFrameDecode> fr; if (FAILED(d->GetFrame(0, &fr))) return false;
    fr->GetSize(&out.w, &out.h);
    ComPtr<IWICFormatConverter> c; f->CreateFormatConverter(&c);
    if (FAILED(c->Initialize(fr.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    out.rgba.resize(size_t(out.w) * out.h * 4);
    return SUCCEEDED(c->CopyPixels(nullptr, out.w * 4, UINT(out.rgba.size()), out.rgba.data()));
}

bool loadPart(int id, bool mask, Image& out) {
    char dir[MAX_PATH]{};
    if (GetEnvironmentVariableA("WP_TEXTURE_DIR", dir, MAX_PATH) > 0 && id < int(std::size(kBackdrops)) && kBackdrops[id]) {
        std::ifstream f(std::string(dir) + "\\backdrops\\" + kBackdrops[id] + (mask ? "_m.jpg" : "_c.jpg"), std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (!bytes.empty()) return decode(bytes.data(), bytes.size(), out);
    }
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW((mask ? 600 : 500) + id), MAKEINTRESOURCEW(10));
    if (!r) return false;
    HGLOBAL h = LoadResource(nullptr, r);
    return decode(LockResource(h), SizeofResource(nullptr, r), out);
}

float toLin(uint8_t v) { float c = v / 255.f; return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }
uint8_t fromLin(float c) {
    c = c <= .0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - .055f;
    return uint8_t(std::lround(std::fmin(std::fmax(c, 0.f), 1.f) * 255));
}

ComPtr<ID3D11ShaderResourceView> makeTexture(Gpu& g, std::vector<Image> chain, DXGI_FORMAT fmt) {
    D3D11_TEXTURE2D_DESC td{}; td.Width = chain[0].w; td.Height = chain[0].h; td.MipLevels = UINT(chain.size()); td.ArraySize = 1;
    td.Format = fmt; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<D3D11_SUBRESOURCE_DATA> init;
    for (auto& m : chain) init.push_back({m.rgba.data(), m.w * 4, 0});
    ComPtr<ID3D11Texture2D> tex; if (FAILED(g.dev->CreateTexture2D(&td, init.data(), &tex))) return nullptr;
    ComPtr<ID3D11ShaderResourceView> srv; if (FAILED(g.dev->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return nullptr;
    return srv;
}

// Mip chain by 2x2 box filtering (clamped at odd edges); rgb in linear light when srgb.
std::vector<Image> mipChain(Image top, bool srgb) {
    std::vector<Image> chain{std::move(top)};
    while (chain.back().w > 1 || chain.back().h > 1) {
        const Image& a = chain.back(); Image b; b.w = std::max(a.w / 2, 1u); b.h = std::max(a.h / 2, 1u);
        b.rgba.resize(size_t(b.w) * b.h * 4);
        for (UINT y = 0; y < b.h; y++) for (UINT x = 0; x < b.w; x++) {
            UINT x0 = std::min(2 * x, a.w - 1), x1 = std::min(2 * x + 1, a.w - 1), y0 = std::min(2 * y, a.h - 1), y1 = std::min(2 * y + 1, a.h - 1);
            const uint8_t* q[4] = {&a.rgba[(size_t(y0) * a.w + x0) * 4], &a.rgba[(size_t(y0) * a.w + x1) * 4], &a.rgba[(size_t(y1) * a.w + x0) * 4], &a.rgba[(size_t(y1) * a.w + x1) * 4]};
            uint8_t* o = &b.rgba[(size_t(y) * b.w + x) * 4];
            for (int ch = 0; ch < 4; ch++)
                o[ch] = srgb && ch < 3 ? fromLin((toLin(q[0][ch]) + toLin(q[1][ch]) + toLin(q[2][ch]) + toLin(q[3][ch])) * .25f)
                                       : uint8_t((q[0][ch] + q[1][ch] + q[2][ch] + q[3][ch] + 2) / 4);
        }
        chain.push_back(std::move(b));
    }
    return chain;
}

struct Backdrop { ComPtr<ID3D11ShaderResourceView> colour, anim; };

// Colour with the coverage (mask red) in alpha; the water mask (green river, blue falls) as its own texture.
Backdrop build(Gpu& g, int id) {
    Backdrop out;
    Image col, msk;
    if (!loadPart(id, false, col)) return out;
    bool hasMask = loadPart(id, true, msk) && msk.w == col.w && msk.h == col.h;
    Image anim; anim.w = col.w; anim.h = col.h; anim.rgba.assign(col.rgba.size(), 0);
    for (size_t p = 0; p < size_t(col.w) * col.h; p++) {
        col.rgba[p * 4 + 3] = hasMask ? msk.rgba[p * 4] : 255;
        if (hasMask) { anim.rgba[p * 4] = msk.rgba[p * 4 + 1]; anim.rgba[p * 4 + 1] = msk.rgba[p * 4 + 2]; }
    }
    out.colour = makeTexture(g, mipChain(std::move(col), true), DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
    out.anim = makeTexture(g, mipChain(std::move(anim), false), DXGI_FORMAT_R8G8B8A8_UNORM);
    return out;
}

// One slot per backdrop id: the map lock is held only to find or publish the slot, and each backdrop is decoded,
// mipmapped and uploaded outside it (call_once), so a card that is playing never waits for the next card's
// backdrop to build; two requests for the same id still build it once (as World::set).
Backdrop& cached(Gpu& g, int id) {
    struct Slot { std::once_flag once; Backdrop b; };
    static std::mutex lock;
    static std::map<int, std::unique_ptr<Slot>> cache;
    Slot* s;
    {
        std::lock_guard<std::mutex> hold(lock);
        auto& p = cache[id];
        if (!p) p = std::make_unique<Slot>();
        s = p.get();
    }
    std::call_once(s->once, [&] { s->b = build(g, id); });
    return s->b;
}
} // namespace

ID3D11ShaderResourceView* backdropTexture(Gpu& g, int id) { return id > 0 ? cached(g, id).colour.Get() : nullptr; }
ID3D11ShaderResourceView* backdropAnimTexture(Gpu& g, int id) { return id > 0 ? cached(g, id).anim.Get() : nullptr; }

namespace {
// tools/make_trees.py prints the tip and width of each card.
const TreeCard kTreeCards[] = {
    {"fir_rime_a", .648f, .87f, true},
    {"fir_rime_b", .758f, .94f, true},
    {"fir_rime_big", .849f, .91f, true},
    {"fir_rime_c", .632f, .95f, true},
    {"spruce_pair", .966f, .92f, false},
    {"pine_yosemite_r", .981f, .512f, true},
    {"pine_yosemite_l", 1.000f, .660f, true},
    {"spruce_norris_a", .973f, .951f, true},
    {"spruce_norris_b", .977f, .818f, true},
    {"spruce_dark_l", .661f, .914f, false},
    {"spruce_dark_r", .675f, .891f, false},
};
constexpr int kCardW = 512, kCardH = 1024;

bool loadTreePart(int layer, bool mask, Image& out) {
    char dir[MAX_PATH]{};
    if (GetEnvironmentVariableA("WP_TEXTURE_DIR", dir, MAX_PATH) > 0) {
        std::ifstream f(std::string(dir) + "\\trees\\" + kTreeCards[layer].name + (mask ? "_m.jpg" : "_c.jpg"), std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (!bytes.empty()) return decode(bytes.data(), bytes.size(), out);
    }
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW((mask ? 800 : 700) + layer), MAKEINTRESOURCEW(10));
    if (!r) return false;
    HGLOBAL h = LoadResource(nullptr, r);
    return decode(LockResource(h), SizeofResource(nullptr, r), out);
}

ComPtr<ID3D11ShaderResourceView> buildTrees(Gpu& g) {
    const int n = int(std::size(kTreeCards));
    std::vector<std::vector<Image>> chains;
    for (int l = 0; l < n; l++) {
        Image col, msk;
        if (!loadTreePart(l, false, col) || col.w != kCardW || col.h != kCardH) return nullptr;
        if (loadTreePart(l, true, msk) && msk.w == col.w && msk.h == col.h)
            for (size_t p = 0; p < size_t(col.w) * col.h; p++) col.rgba[p * 4 + 3] = msk.rgba[p * 4 + 1];
        // Guarantee a clean transparent top margin so mip filtering can never draw horizontal bars above treetops.
        for (UINT y = 0; y < 4 && y < col.h; y++)
            for (UINT x = 0; x < col.w; x++) col.rgba[(size_t(y) * col.w + x) * 4 + 3] = 0;
        // Mips: colour averaged in linear light weighted by coverage (no dark fringes), coverage averaged and then
        // lifted slightly so far trees do not thin away as alpha testing eats their averaged edges.
        std::vector<Image> chain{col};
        while (chain.back().w > 1 || chain.back().h > 1) {
            const Image& a = chain.back(); Image b; b.w = std::max(a.w / 2, 1u); b.h = std::max(a.h / 2, 1u);
            b.rgba.resize(size_t(b.w) * b.h * 4);
            for (UINT y = 0; y < b.h; y++) for (UINT x = 0; x < b.w; x++) {
                UINT x0 = std::min(2 * x, a.w - 1), x1 = std::min(2 * x + 1, a.w - 1), y0 = std::min(2 * y, a.h - 1), y1 = std::min(2 * y + 1, a.h - 1);
                const uint8_t* q[4] = {&a.rgba[(size_t(y0) * a.w + x0) * 4], &a.rgba[(size_t(y0) * a.w + x1) * 4], &a.rgba[(size_t(y1) * a.w + x0) * 4], &a.rgba[(size_t(y1) * a.w + x1) * 4]};
                uint8_t* o = &b.rgba[(size_t(y) * b.w + x) * 4];
                float wsum = 0, al = 0, c3[3] = {};
                for (auto* p : q) { float w = p[3] / 255.f + .002f; wsum += w; al += p[3] / 255.f; for (int ch = 0; ch < 3; ch++) c3[ch] += toLin(p[ch]) * w; }
                for (int ch = 0; ch < 3; ch++) o[ch] = fromLin(c3[ch] / wsum);
                o[3] = (y == 0 && b.h > 4) ? 0 : uint8_t(std::lround(std::fmin(1.f, al * .25f * 1.12f) * 255));
            }
            chain.push_back(std::move(b));
        }
        chains.push_back(std::move(chain));
    }
    D3D11_TEXTURE2D_DESC td{}; td.Width = kCardW; td.Height = kCardH; td.MipLevels = UINT(chains[0].size()); td.ArraySize = UINT(n);
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<D3D11_SUBRESOURCE_DATA> init;
    for (auto& ch : chains) for (auto& m : ch) init.push_back({m.rgba.data(), m.w * 4, 0});
    ComPtr<ID3D11Texture2D> tex; if (FAILED(g.dev->CreateTexture2D(&td, init.data(), &tex))) return nullptr;
    ComPtr<ID3D11ShaderResourceView> srv; if (FAILED(g.dev->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return nullptr;
    return srv;
}
} // namespace

ID3D11ShaderResourceView* treeCardsTexture(Gpu& g) {
    static std::mutex lock;
    static ComPtr<ID3D11ShaderResourceView> srv;
    static bool tried = false;
    std::lock_guard<std::mutex> hold(lock);
    if (!tried) { tried = true; srv = buildTrees(g); }
    return srv.Get();
}

const TreeCard* treeCards(int& count) { count = int(std::size(kTreeCards)); return kTreeCards; }

namespace {
// tools/make_signs.py outputs: textures/signs/<name>.png, RCDATA 900 + layer.
const char* const kSignNames[] = {
    "town_00", "town_01", "town_02", "town_03", "town_04", "town_05",
    "town_06", "town_07", "town_08", "town_09", "town_10", "town_11",
    "station", "cutter", "sled", "stall", "mill", "loco", "tender", "coach",
};
constexpr int kSignW = 768, kSignH = 256;

bool loadSignLayer(int layer, Image& out) {
    char dir[MAX_PATH]{};
    if (GetEnvironmentVariableA("WP_TEXTURE_DIR", dir, MAX_PATH) > 0) {
        std::ifstream f(std::string(dir) + "\\signs\\" + kSignNames[layer] + ".png", std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (!bytes.empty()) return decode(bytes.data(), bytes.size(), out);
    }
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(900 + layer), MAKEINTRESOURCEW(10));
    if (!r) return false;
    HGLOBAL h = LoadResource(nullptr, r);
    return decode(LockResource(h), SizeofResource(nullptr, r), out);
}

ComPtr<ID3D11ShaderResourceView> buildSigns(Gpu& g) {
    const int n = int(std::size(kSignNames));
    std::vector<std::vector<Image>> chains;
    for (int l = 0; l < n; l++) {
        Image img;
        if (!loadSignLayer(l, img) || img.w != kSignW || img.h != kSignH) return nullptr;
        chains.push_back(mipChain(std::move(img), true));
    }
    D3D11_TEXTURE2D_DESC td{}; td.Width = kSignW; td.Height = kSignH; td.MipLevels = UINT(chains[0].size()); td.ArraySize = UINT(n);
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<D3D11_SUBRESOURCE_DATA> init;
    for (auto& ch : chains) for (auto& m : ch) init.push_back({m.rgba.data(), m.w * 4, 0});
    ComPtr<ID3D11Texture2D> tex; if (FAILED(g.dev->CreateTexture2D(&td, init.data(), &tex))) return nullptr;
    ComPtr<ID3D11ShaderResourceView> srv; if (FAILED(g.dev->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return nullptr;
    return srv;
}
} // namespace

ID3D11ShaderResourceView* signCardsTexture(Gpu& g) {
    static std::mutex lock;
    static ComPtr<ID3D11ShaderResourceView> srv;
    static bool tried = false;
    std::lock_guard<std::mutex> hold(lock);
    if (!tried) { tried = true; srv = buildSigns(g); }
    return srv.Get();
}

} // namespace wp
