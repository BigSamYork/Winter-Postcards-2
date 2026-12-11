// macOS Metal GPU wrapper, mesh upload, texture/backdrop/tree/sign loading, and ImageIO PNG/JPEG I/O.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include "../render/gpu.hpp"
#include "../render/mesh.hpp"
#include "../render/textures.hpp"
#include "../render/backdrop.hpp"
#include "../core/image.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace wp {

std::string macResourcePath(const std::string& relPath) {
    if (relPath.rfind("textures/", 0) == 0) {
        if (const char* env = std::getenv("WP_TEXTURE_DIR"); env && *env) {
            std::string p = std::string(env) + "/" + relPath.substr(9);
            if ([[NSFileManager defaultManager] fileExistsAtPath:[NSString stringWithUTF8String:p.c_str()]])
                return p;
        }
    }
    @autoreleasepool {
        NSString* resDir = [[NSBundle mainBundle] resourcePath];
        if (resDir) {
            NSString* candidate = [resDir stringByAppendingPathComponent:[NSString stringWithUTF8String:relPath.c_str()]];
            if ([[NSFileManager defaultManager] fileExistsAtPath:candidate])
                return std::string([candidate UTF8String]);
        }
    }
    return relPath;
}

void Gpu::create(bool /*forceWarp*/) {
    @autoreleasepool {
        id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
        if (!dev) throw std::runtime_error("No Metal GPU device available on this Mac");
        id<MTLCommandQueue> q = [dev newCommandQueue];
        if (!q) throw std::runtime_error("Failed to create Metal command queue");

        std::string libPath = macResourcePath("default.metallib");
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:libPath.c_str()]];
        NSError* err = nil;
        id<MTLLibrary> lib = [dev newLibraryWithURL:url error:&err];
        if (!lib) {
            std::string msg = "Failed to load Metal shader library at " + libPath;
            if (err) msg += ": " + std::string([[err localizedDescription] UTF8String]);
            throw std::runtime_error(msg);
        }
        device = (__bridge_retained void*)dev;
        queue = (__bridge_retained void*)q;
        library = (__bridge_retained void*)lib;
    }
}

void Gpu::destroy() {
    @autoreleasepool {
        if (library) { id<MTLLibrary> tmp = (__bridge_transfer id<MTLLibrary>)library; (void)tmp; library = nullptr; }
        if (queue) { id<MTLCommandQueue> tmp = (__bridge_transfer id<MTLCommandQueue>)queue; (void)tmp; queue = nullptr; }
        if (device) { id<MTLDevice> tmp = (__bridge_transfer id<MTLDevice>)device; (void)tmp; device = nullptr; }
    }
}

// ------------------------------------------------------------------ GpuMesh (Metal buffers)
void GpuMesh::upload(Gpu& gpu, const MeshData& d) {
    release();
    if (d.v.empty() || d.i.empty()) return;
    @autoreleasepool {
        id<MTLDevice> dev = (__bridge id<MTLDevice>)gpu.device;
        id<MTLBuffer> vbuf = [dev newBufferWithBytes:d.v.data()
                                              length:d.v.size() * sizeof(Vertex)
                                             options:MTLResourceStorageModeShared];
        id<MTLBuffer> ibuf = [dev newBufferWithBytes:d.i.data()
                                              length:d.i.size() * sizeof(uint32_t)
                                             options:MTLResourceStorageModeShared];
        vb = (__bridge_retained void*)vbuf;
        ib = (__bridge_retained void*)ibuf;
        count = uint32_t(d.i.size());
        MeshData tmp; tmp.v = d.v; tmp.computeBounds(); lo = tmp.lo; hi = tmp.hi;
        cutout = std::any_of(d.v.begin(), d.v.end(), [](const Vertex& x) { return x.c[3] == M_PHOTOTREE; });
    }
}

void GpuMesh::release() {
    @autoreleasepool {
        if (vb) { id<MTLBuffer> tmp = (__bridge_transfer id<MTLBuffer>)vb; (void)tmp; vb = nullptr; }
        if (ib) { id<MTLBuffer> tmp = (__bridge_transfer id<MTLBuffer>)ib; (void)tmp; ib = nullptr; }
        count = 0;
    }
}

// ------------------------------------------------------------------ ImageIO decode/encode helpers
namespace {

std::string wstringToUtf8(const std::wstring& ws) {
    std::string out;
    out.reserve(ws.size());
    for (wchar_t wc : ws) {
        uint32_t cp = uint32_t(wc);
        if (cp < 0x80) out.push_back(char(cp));
        else if (cp < 0x800) {
            out.push_back(char(0xC0 | (cp >> 6)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(char(0xE0 | (cp >> 12)));
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(char(0xF0 | (cp >> 18)));
            out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

bool decodeFileRGBA(const std::string& path, int& outW, int& outH, std::vector<uint8_t>& rgba, int forceSize = 0) {
    @autoreleasepool {
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
        CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
        if (!src) return false;
        CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, nullptr);
        CFRelease(src);
        if (!img) return false;

        int w = forceSize > 0 ? forceSize : int(CGImageGetWidth(img));
        int h = forceSize > 0 ? forceSize : int(CGImageGetHeight(img));
        rgba.assign(size_t(w) * size_t(h) * 4, 0);
        CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef ctx = CGBitmapContextCreate(rgba.data(), size_t(w), size_t(h), 8, size_t(w) * 4, cs,
                                                 kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(cs);
        if (!ctx) { CGImageRelease(img); return false; }
        CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
        CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), img);
        CGContextRelease(ctx);
        CGImageRelease(img);

        // Un-premultiply straight alpha for PNGs with translucent pixels (no-op for opaque JPEGs).
        for (size_t i = 0; i < rgba.size(); i += 4) {
            uint8_t a = rgba[i + 3];
            if (a > 0 && a < 255) {
                rgba[i + 0] = uint8_t(std::min<int>(255, (int(rgba[i + 0]) * 255 + a / 2) / a));
                rgba[i + 1] = uint8_t(std::min<int>(255, (int(rgba[i + 1]) * 255 + a / 2) / a));
                rgba[i + 2] = uint8_t(std::min<int>(255, (int(rgba[i + 2]) * 255 + a / 2) / a));
            }
        }
        outW = w; outH = h;
        return true;
    }
}

float toLin(uint8_t v) { float c = v / 255.f; return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }
uint8_t fromLin(float c) {
    c = c <= .0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - .055f;
    return uint8_t(std::lround(std::fmin(std::fmax(c, 0.f), 1.f) * 255));
}

struct ImgData { int w = 0, h = 0; std::vector<uint8_t> rgba; };

std::vector<ImgData> mipChain(ImgData top, bool srgb) {
    std::vector<ImgData> chain{std::move(top)};
    while (chain.back().w > 1 || chain.back().h > 1) {
        const ImgData& a = chain.back();
        ImgData b; b.w = std::max(a.w / 2, 1); b.h = std::max(a.h / 2, 1);
        b.rgba.resize(size_t(b.w) * size_t(b.h) * 4);
        for (int y = 0; y < b.h; y++) for (int x = 0; x < b.w; x++) {
            int x0 = std::min(2 * x, a.w - 1), x1 = std::min(2 * x + 1, a.w - 1);
            int y0 = std::min(2 * y, a.h - 1), y1 = std::min(2 * y + 1, a.h - 1);
            const uint8_t* q[4] = {
                &a.rgba[(size_t(y0) * a.w + x0) * 4], &a.rgba[(size_t(y0) * a.w + x1) * 4],
                &a.rgba[(size_t(y1) * a.w + x0) * 4], &a.rgba[(size_t(y1) * a.w + x1) * 4]
            };
            uint8_t* o = &b.rgba[(size_t(y) * b.w + x) * 4];
            for (int ch = 0; ch < 4; ch++)
                o[ch] = (srgb && ch < 3)
                    ? fromLin((toLin(q[0][ch]) + toLin(q[1][ch]) + toLin(q[2][ch]) + toLin(q[3][ch])) * .25f)
                    : uint8_t((q[0][ch] + q[1][ch] + q[2][ch] + q[3][ch] + 2) / 4);
        }
        chain.push_back(std::move(b));
    }
    return chain;
}

GpuTextureHandle upload2D(Gpu& g, const std::vector<ImgData>& chain, bool srgb) {
    @autoreleasepool {
        id<MTLDevice> dev = (__bridge id<MTLDevice>)g.device;
        MTLTextureDescriptor* td = [[MTLTextureDescriptor alloc] init];
        td.textureType = MTLTextureType2D;
        td.pixelFormat = srgb ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;
        td.width = NSUInteger(chain[0].w);
        td.height = NSUInteger(chain[0].h);
        td.mipmapLevelCount = NSUInteger(chain.size());
        td.usage = MTLTextureUsageShaderRead;
        td.storageMode = dev.hasUnifiedMemory ? MTLStorageModeShared : MTLStorageModeManaged;
        id<MTLTexture> tex = [dev newTextureWithDescriptor:td];
        for (size_t m = 0; m < chain.size(); m++) {
            const auto& img = chain[m];
            [tex replaceRegion:MTLRegionMake2D(0, 0, NSUInteger(img.w), NSUInteger(img.h))
                   mipmapLevel:NSUInteger(m)
                     withBytes:img.rgba.data()
                   bytesPerRow:NSUInteger(img.w * 4)];
        }
        return (__bridge_retained void*)tex;
    }
}

GpuTextureHandle upload2DArray(Gpu& g, const std::vector<std::vector<ImgData>>& chains, bool srgb) {
    @autoreleasepool {
        id<MTLDevice> dev = (__bridge id<MTLDevice>)g.device;
        MTLTextureDescriptor* td = [[MTLTextureDescriptor alloc] init];
        td.textureType = MTLTextureType2DArray;
        td.pixelFormat = srgb ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;
        td.width = NSUInteger(chains[0][0].w);
        td.height = NSUInteger(chains[0][0].h);
        td.arrayLength = NSUInteger(chains.size());
        td.mipmapLevelCount = NSUInteger(chains[0].size());
        td.usage = MTLTextureUsageShaderRead;
        td.storageMode = dev.hasUnifiedMemory ? MTLStorageModeShared : MTLStorageModeManaged;
        id<MTLTexture> tex = [dev newTextureWithDescriptor:td];
        for (size_t s = 0; s < chains.size(); s++) {
            for (size_t m = 0; m < chains[s].size(); m++) {
                const auto& img = chains[s][m];
                [tex replaceRegion:MTLRegionMake2D(0, 0, NSUInteger(img.w), NSUInteger(img.h))
                       mipmapLevel:NSUInteger(m)
                             slice:NSUInteger(s)
                         withBytes:img.rgba.data()
                       bytesPerRow:NSUInteger(img.w * 4)
                     bytesPerImage:NSUInteger(img.w * img.h * 4)];
            }
        }
        return (__bridge_retained void*)tex;
    }
}

// Keep in exact sync with src/render/textures.cpp kTextureLayers and shaders/scene.hlsl T_*.
const char* const kTextureLayers[] = {
    "rock_strata", "rock_ledge", "rock_boulder", "bark_scaly", "bark_furrow", "wood_grain", "wood_paint",
    "snow_fine", "snow_drift", "ice_natural", "ice_rink", "cloth", "felt", "knit", "leather", "brick",
    "roof", "plaster", "asphalt", "sand", "dune", "needles", "clay", "cotton", "water", "falls",
    "horse_coat", "reindeer_fur", "sheep_wool", "workshop_floor", "workshop_wall", "bench_wood",
    "limestone_ashlar", "rundle_stone", "sleigh_lacquer", "gift_wrap",
};
constexpr int kMatLayers = int(std::size(kTextureLayers));
constexpr int kMatSize = 512;

const char* const kBackdrops[] = {
    nullptr, "mcdonald", "arctic", "yellowstone", "zion", "trempealeau", "zion_overlook", "grand_canyon",
    "joshua_tree", "death_valley", "rainier_peak", "robson_ridge", "superior_shore", "alpine_crest",
    "lighthouse_wp1", "winter_wonderland",
};

const TreeCard kTreeCards[] = {
    {"fir_rime_a", .648f, .87f, true}, {"fir_rime_b", .758f, .94f, true}, {"fir_rime_big", .849f, .91f, true},
    {"fir_rime_c", .632f, .95f, true}, {"spruce_pair", .966f, .92f, false}, {"pine_yosemite_r", .981f, .512f, true},
    {"pine_yosemite_l", 1.000f, .660f, true}, {"spruce_norris_a", .973f, .951f, true},
    {"spruce_norris_b", .977f, .818f, true}, {"spruce_dark_l", .661f, .914f, false}, {"spruce_dark_r", .675f, .891f, false},
};

const char* const kSignNames[] = {
    "town_00", "town_01", "town_02", "town_03", "town_04", "town_05",
    "town_06", "town_07", "town_08", "town_09", "town_10", "town_11",
    "station", "cutter", "sled", "stall", "mill", "loco", "tender", "coach",
};

struct BackdropPair { GpuTextureHandle colour = nullptr, anim = nullptr; };

BackdropPair buildBackdrop(Gpu& g, int id) {
    BackdropPair out;
    if (id <= 0 || id >= int(std::size(kBackdrops)) || !kBackdrops[id]) return out;
    ImgData col, msk;
    std::string base = "textures/backdrops/" + std::string(kBackdrops[id]);
    if (!decodeFileRGBA(macResourcePath(base + "_c.jpg"), col.w, col.h, col.rgba)) return out;
    bool hasMask = decodeFileRGBA(macResourcePath(base + "_m.jpg"), msk.w, msk.h, msk.rgba) && msk.w == col.w && msk.h == col.h;
    ImgData anim; anim.w = col.w; anim.h = col.h; anim.rgba.assign(col.rgba.size(), 0);
    for (size_t p = 0; p < size_t(col.w) * size_t(col.h); p++) {
        col.rgba[p * 4 + 3] = hasMask ? msk.rgba[p * 4] : 255;
        if (hasMask) { anim.rgba[p * 4] = msk.rgba[p * 4 + 1]; anim.rgba[p * 4 + 1] = msk.rgba[p * 4 + 2]; }
    }
    out.colour = upload2D(g, mipChain(std::move(col), true), true);
    out.anim = upload2D(g, mipChain(std::move(anim), false), false);
    return out;
}

BackdropPair& cachedBackdrop(Gpu& g, int id) {
    static std::mutex lock;
    static std::map<int, BackdropPair> cache;
    std::lock_guard<std::mutex> hold(lock);
    auto it = cache.find(id);
    if (it == cache.end()) it = cache.emplace(id, buildBackdrop(g, id)).first;
    return it->second;
}

GpuTextureHandle buildTrees(Gpu& g) {
    const int n = int(std::size(kTreeCards));
    std::vector<std::vector<ImgData>> chains;
    for (int l = 0; l < n; l++) {
        ImgData col, msk;
        std::string base = "textures/trees/" + std::string(kTreeCards[l].name);
        if (!decodeFileRGBA(macResourcePath(base + "_c.jpg"), col.w, col.h, col.rgba)) return nullptr;
        if (decodeFileRGBA(macResourcePath(base + "_m.jpg"), msk.w, msk.h, msk.rgba) && msk.w == col.w && msk.h == col.h)
            for (size_t p = 0; p < size_t(col.w) * size_t(col.h); p++) col.rgba[p * 4 + 3] = msk.rgba[p * 4 + 1];
        for (int y = 0; y < 4 && y < col.h; y++)
            for (int x = 0; x < col.w; x++) col.rgba[(size_t(y) * col.w + x) * 4 + 3] = 0;
        std::vector<ImgData> chain{std::move(col)};
        while (chain.back().w > 1 || chain.back().h > 1) {
            const ImgData& a = chain.back();
            ImgData b; b.w = std::max(a.w / 2, 1); b.h = std::max(a.h / 2, 1);
            b.rgba.resize(size_t(b.w) * size_t(b.h) * 4);
            for (int y = 0; y < b.h; y++) for (int x = 0; x < b.w; x++) {
                int x0 = std::min(2 * x, a.w - 1), x1 = std::min(2 * x + 1, a.w - 1);
                int y0 = std::min(2 * y, a.h - 1), y1 = std::min(2 * y + 1, a.h - 1);
                const uint8_t* q[4] = {
                    &a.rgba[(size_t(y0) * a.w + x0) * 4], &a.rgba[(size_t(y0) * a.w + x1) * 4],
                    &a.rgba[(size_t(y1) * a.w + x0) * 4], &a.rgba[(size_t(y1) * a.w + x1) * 4]
                };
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
    return upload2DArray(g, chains, true);
}

GpuTextureHandle buildSigns(Gpu& g) {
    const int n = int(std::size(kSignNames));
    std::vector<std::vector<ImgData>> chains;
    for (int l = 0; l < n; l++) {
        ImgData img;
        std::string p = "textures/signs/" + std::string(kSignNames[l]) + ".png";
        if (!decodeFileRGBA(macResourcePath(p), img.w, img.h, img.rgba)) return nullptr;
        chains.push_back(mipChain(std::move(img), true));
    }
    return upload2DArray(g, chains, true);
}

} // namespace

// ------------------------------------------------------------------ Public texture/backdrop APIs
int textureLayerCount() { return kMatLayers; }
const char* textureLayerName(int layer) { return layer >= 0 && layer < kMatLayers ? kTextureLayers[layer] : "?"; }

void MaterialTextures::load(Gpu& g) {
    std::vector<std::vector<ImgData>> alb(kMatLayers), surf(kMatLayers);
    loaded = 0;
    for (int l = 0; l < kMatLayers; l++) {
        for (int k = 0; k < 2; k++) {
            ImgData img;
            std::string rel = std::string("textures/") + kTextureLayers[l] + (k == 0 ? "_a.jpg" : "_s.jpg");
            bool ok = decodeFileRGBA(macResourcePath(rel), img.w, img.h, img.rgba, kMatSize);
            if (!ok) {
                img.w = img.h = kMatSize;
                img.rgba.assign(size_t(kMatSize) * kMatSize * 4, 0);
                for (size_t p = 0; p < img.rgba.size(); p += 4) {
                    if (k == 0) { img.rgba[p] = img.rgba[p + 1] = img.rgba[p + 2] = 128; }
                    else { img.rgba[p] = img.rgba[p + 1] = 128; img.rgba[p + 2] = 200; }
                    img.rgba[p + 3] = 255;
                }
            } else if (k == 0) loaded++;
            (k == 0 ? alb : surf)[size_t(l)] = mipChain(std::move(img), k == 0);
        }
    }
    albedo = upload2DArray(g, alb, true);
    surface = upload2DArray(g, surf, false);
    layers = kMatLayers; size = kMatSize;
}

TexView backdropTexture(Gpu& g, int id) { return id > 0 ? cachedBackdrop(g, id).colour : nullptr; }
TexView backdropAnimTexture(Gpu& g, int id) { return id > 0 ? cachedBackdrop(g, id).anim : nullptr; }

TexView treeCardsTexture(Gpu& g) {
    static std::mutex lock;
    static GpuTextureHandle tex = nullptr;
    static bool tried = false;
    std::lock_guard<std::mutex> hold(lock);
    if (!tried) { tried = true; tex = buildTrees(g); }
    return tex;
}

const TreeCard* treeCards(int& count) { count = int(std::size(kTreeCards)); return kTreeCards; }

TexView signCardsTexture(Gpu& g) {
    static std::mutex lock;
    static GpuTextureHandle tex = nullptr;
    static bool tried = false;
    std::lock_guard<std::mutex> hold(lock);
    if (!tried) { tried = true; tex = buildSigns(g); }
    return tex;
}

// ------------------------------------------------------------------ ImageIO writeImage / readImage
void writeImage(const std::wstring& path, int w, int h, const std::vector<uint8_t>& rgba, float jpegQuality) {
    @autoreleasepool {
        std::string u8 = wstringToUtf8(path);
        bool jpg = u8.size() >= 4 && (u8.substr(u8.size() - 4) == ".jpg" || u8.substr(u8.size() - 4) == ".JPG");
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:u8.c_str()]];
        CFStringRef uti = jpg ? (__bridge CFStringRef)UTTypeJPEG.identifier : (__bridge CFStringRef)UTTypePNG.identifier;
        CGImageDestinationRef dst = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, uti, 1, nullptr);
        if (!dst) throw std::runtime_error("Failed to create image destination: " + u8);
        CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGDataProviderRef prov = CGDataProviderCreateWithData(nullptr, rgba.data(), rgba.size(), nullptr);
        CGImageRef img = CGImageCreate(size_t(w), size_t(h), 8, 32, size_t(w) * 4, cs,
                                       kCGImageAlphaNoneSkipLast | kCGBitmapByteOrder32Big, prov, nullptr, false, kCGRenderingIntentDefault);
        NSDictionary* props = jpg ? @{ (__bridge NSString*)kCGImageDestinationLossyCompressionQuality : @(jpegQuality) } : nil;
        CGImageDestinationAddImage(dst, img, (__bridge CFDictionaryRef)props);
        bool ok = CGImageDestinationFinalize(dst);
        CGImageRelease(img);
        CGDataProviderRelease(prov);
        CGColorSpaceRelease(cs);
        CFRelease(dst);
        if (!ok) throw std::runtime_error("Failed to write image: " + u8);
    }
}

bool readImage(const std::wstring& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    return decodeFileRGBA(wstringToUtf8(path), w, h, rgba);
}

} // namespace wp
