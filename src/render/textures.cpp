#include "textures.hpp"
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

namespace wp {

namespace {
// Layer names: the files are textures/<name>_a.jpg (albedo) and textures/<name>_s.jpg (surface).
const char* const kTextureLayers[] = {
    "rock_strata",   // 0  canyon sandstone
    "rock_ledge",    // 1  gorge tuff, sea cliffs
    "rock_boulder",  // 2  boulders, hearth stones
    "bark_scaly",    // 3  conifer bark
    "bark_furrow",   // 4  broadleaf bark (the elm, bare trees, Joshua trees)
    "wood_grain",    // 5  logs, posts, sleds, tools
    "wood_paint",    // 6  painted boards
    "snow_fine",     // 7  fresh snow
    "snow_drift",    // 8  wind-rippled snow
    "ice_natural",   // 9  lake and river ice
    "ice_rink",      // 10 skated ice (scratches)
    "cloth",         // 11 woven wool
    "felt",          // 12 felt (miniature)
    "knit",          // 13 stocking-stitch knit
    "leather",       // 14 leather
    "brick",         // 15 brick
    "roof",          // 16 roof tiles
    "plaster",       // 17 plaster and render
    "asphalt",       // 18 asphalt
    "sand",          // 19 river sand
    "dune",          // 20 wind-rippled desert sand
    "needles",       // 21 conifer needles
    "clay",          // 22 modelling clay (miniature)
    "cotton",        // 23 cotton wool (miniature)
    "water",         // 24 running water: ripple normals, foam in the roughness channel
    "falls",         // 25 falling water: strands (normals), density in the roughness channel
    "horse_coat",    // 26 short sleek directional equine coat hair + subtle dappling
    "reindeer_fur",  // 27 coarse clumped Arctic hollow-hair winter pelage (reindeer & donkey)
    "sheep_wool",    // 28 crimped winter sheep fleece locks & soft fibrous curls
    "workshop_floor",// 29 wide-plank seasoned hardwood workshop floorboards (WoodFloor040)
    "workshop_wall", // 30 hand-troweled aged rustic workshop plaster (Plaster003)
    "bench_wood",    // 31 seasoned oak carpenter workbench & wainscot planks (Planks023A)
    "limestone_ashlar", // 32 dressed 19th-century cut-limestone ashlar masonry (Trempealeau / heritage)
    "rundle_stone",  // 33 coursed alpine Rundle quarry stone masonry (downtown Banff)
    "sleigh_lacquer",// 34 Victorian lacquered wood & gold-leaf filigree sleigh panels (Santa's Sleigh)
    "gift_wrap",     // 35 festive woven holiday wrapping paper with metallic gold foil snowflakes & tartan
};
constexpr int kLayers = int(std::size(kTextureLayers));
constexpr int kSize = 512;

ComPtr<IWICImagingFactory> wicFactory() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> f;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    return f;
}

// Decodes a PNG/JPEG held in memory to RGBA8 at kSize x kSize.
bool decode(IWICImagingFactory* f, const void* data, size_t bytes, std::vector<uint8_t>& rgba) {
    ComPtr<IWICStream> s;
    if (FAILED(f->CreateStream(&s)) || FAILED(s->InitializeFromMemory((BYTE*)data, DWORD(bytes)))) return false;
    ComPtr<IWICBitmapDecoder> d;
    if (FAILED(f->CreateDecoderFromStream(s.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d))) return false;
    ComPtr<IWICBitmapFrameDecode> fr; if (FAILED(d->GetFrame(0, &fr))) return false;
    ComPtr<IWICBitmapSource> src = fr;
    UINT w = 0, h = 0; fr->GetSize(&w, &h);
    if (w != kSize || h != kSize) {
        ComPtr<IWICBitmapScaler> sc; f->CreateBitmapScaler(&sc);
        if (FAILED(sc->Initialize(fr.Get(), kSize, kSize, WICBitmapInterpolationModeFant))) return false;
        src = sc;
    }
    ComPtr<IWICFormatConverter> c; f->CreateFormatConverter(&c);
    if (FAILED(c->Initialize(src.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    rgba.resize(size_t(kSize) * kSize * 4);
    return SUCCEEDED(c->CopyPixels(nullptr, kSize * 4, UINT(rgba.size()), rgba.data()));
}

bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !out.empty();
}

float toLin(uint8_t v) { float c = v / 255.f; return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }
uint8_t fromLin(float c) {
    c = c <= .0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - .055f;
    return uint8_t(std::lround(std::fmin(std::fmax(c, 0.f), 1.f) * 255));
}

// Full mip chain by 2x2 box filtering (wraps, since every layer tiles). Albedo rgb is averaged in linear light.
std::vector<std::vector<uint8_t>> mips(const std::vector<uint8_t>& top, bool srgb) {
    std::vector<std::vector<uint8_t>> chain{top};
    int n = kSize;
    while (n > 1) {
        const auto& a = chain.back(); int m = n / 2;
        std::vector<uint8_t> b(size_t(m) * m * 4);
        for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) for (int ch = 0; ch < 4; ch++) {
            const uint8_t* p = &a[(size_t(2 * y) * n + 2 * x) * 4 + ch];
            uint8_t v[4] = {p[0], p[4], p[size_t(n) * 4], p[size_t(n) * 4 + 4]};
            if (srgb && ch < 3) b[(size_t(y) * m + x) * 4 + ch] = fromLin((toLin(v[0]) + toLin(v[1]) + toLin(v[2]) + toLin(v[3])) * .25f);
            else b[(size_t(y) * m + x) * 4 + ch] = uint8_t((v[0] + v[1] + v[2] + v[3] + 2) / 4);
        }
        chain.push_back(std::move(b)); n = m;
    }
    return chain;
}

ComPtr<ID3D11ShaderResourceView> makeArray(Gpu& g, const std::vector<std::vector<uint8_t>>& layers, bool srgb) {
    auto first = mips(layers[0], srgb);
    UINT levels = UINT(first.size());
    D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = kSize; td.MipLevels = levels; td.ArraySize = UINT(layers.size());
    td.Format = srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<std::vector<std::vector<uint8_t>>> all; all.reserve(layers.size());
    std::vector<D3D11_SUBRESOURCE_DATA> init;
    for (size_t l = 0; l < layers.size(); l++) {
        all.push_back(l == 0 ? first : mips(layers[l], srgb));
        int n = kSize;
        for (auto& m : all.back()) { init.push_back({m.data(), UINT(n * 4), 0}); n = std::max(n / 2, 1); }
    }
    ComPtr<ID3D11Texture2D> tex; check(g.dev->CreateTexture2D(&td, init.data(), &tex), "material texture array");
    ComPtr<ID3D11ShaderResourceView> srv; check(g.dev->CreateShaderResourceView(tex.Get(), nullptr, &srv), "material texture SRV");
    return srv;
}
} // namespace

int textureLayerCount() { return kLayers; }
const char* textureLayerName(int layer) { return layer >= 0 && layer < kLayers ? kTextureLayers[layer] : "?"; }

void MaterialTextures::load(Gpu& g) {
    auto f = wicFactory();
    char dir[MAX_PATH]{};
    bool fromDir = GetEnvironmentVariableA("WP_TEXTURE_DIR", dir, MAX_PATH) > 0;
    std::vector<std::vector<uint8_t>> alb(kLayers), surf(kLayers);
    loaded = 0;
    for (int l = 0; l < kLayers; l++) {
        for (int k = 0; k < 2; k++) {
            auto& dst = (k == 0 ? alb : surf)[size_t(l)];
            bool ok = false;
            if (fromDir) {
                std::vector<uint8_t> bytes;
                std::string path = std::string(dir) + "\\" + kTextureLayers[l] + (k == 0 ? "_a.jpg" : "_s.jpg");
                ok = f && readFile(path, bytes) && decode(f.Get(), bytes.data(), bytes.size(), dst);
            } else if (HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW((k == 0 ? 300 : 400) + l), MAKEINTRESOURCEW(10))) {
                HGLOBAL h = LoadResource(nullptr, r);
                ok = f && decode(f.Get(), LockResource(h), SizeofResource(nullptr, r), dst);
            }
            if (!ok) {  // neutral: mid grey / flat, rough
                dst.assign(size_t(kSize) * kSize * 4, 0);
                for (size_t p = 0; p < dst.size(); p += 4) {
                    if (k == 0) { dst[p] = dst[p + 1] = dst[p + 2] = 128; }
                    else { dst[p] = dst[p + 1] = 128; dst[p + 2] = 200; }
                    dst[p + 3] = 255;
                }
            } else if (k == 0) loaded++;
        }
    }
    albedo = makeArray(g, alb, true);
    surface = makeArray(g, surf, false);
    layers = kLayers; size = kSize;
}

} // namespace wp
