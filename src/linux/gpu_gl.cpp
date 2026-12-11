// Linux OpenGL 4.5 GPU resource management, mesh upload, libpng/libjpeg image I/O,
// material texture arrays, backdrops, photo tree cards, and painted signboards.
#include "gl_loader.hpp"
#include "../render/gpu.hpp"
#include "../render/mesh.hpp"
#include "../render/textures.hpp"
#include "../render/backdrop.hpp"
#include "../core/image.hpp"

#include <jpeglib.h>
#include <png.h>
#include <unistd.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace wp {

namespace {

std::string exeDir() {
    char buf[4096]{};
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return ".";
    buf[n] = '\0';
    return std::filesystem::path(buf).parent_path().string();
}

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

bool decodeJpeg(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    jpeg_decompress_struct cinfo{};
    jpeg_error_mgr jerr{};
    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, f);
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo); std::fclose(f); return false;
    }
    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);
    w = int(cinfo.output_width); h = int(cinfo.output_height);
    rgba.resize(size_t(w) * size_t(h) * 4);
    std::vector<uint8_t> row(size_t(w) * 3);
    while (cinfo.output_scanline < cinfo.output_height) {
        int y = int(cinfo.output_scanline);
        JSAMPROW rp = row.data();
        jpeg_read_scanlines(&cinfo, &rp, 1);
        uint8_t* dst = &rgba[size_t(y) * size_t(w) * 4];
        for (int x = 0; x < w; x++) {
            dst[x * 4 + 0] = row[x * 3 + 0];
            dst[x * 4 + 1] = row[x * 3 + 1];
            dst[x * 4 + 2] = row[x * 3 + 2];
            dst[x * 4 + 3] = 255;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    std::fclose(f);
    return true;
}

bool decodePng(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png) { std::fclose(f); return false; }
    png_infop info = png_create_info_struct(png);
    if (!info || setjmp(png_jmpbuf(png))) {
        png_destroy_read_struct(&png, &info, nullptr); std::fclose(f); return false;
    }
    png_init_io(png, f);
    png_read_info(png, info);
    w = int(png_get_image_width(png, info));
    h = int(png_get_image_height(png, info));
    png_byte ct = png_get_color_type(png, info);
    png_byte bd = png_get_bit_depth(png, info);
    if (bd == 16) png_set_strip_16(png);
    if (ct == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (ct == PNG_COLOR_TYPE_GRAY && bd < 8) png_set_expand_gray_1_2_4_to_8(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (ct == PNG_COLOR_TYPE_RGB || ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_PALETTE)
        png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
    if (ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png);
    png_read_update_info(png, info);
    rgba.resize(size_t(w) * size_t(h) * 4);
    std::vector<png_bytep> rows(static_cast<size_t>(h));
    for (int y = 0; y < h; y++) rows[size_t(y)] = &rgba[size_t(y) * size_t(w) * 4];
    png_read_image(png, rows.data());
    png_destroy_read_struct(&png, &info, nullptr);
    std::fclose(f);
    return true;
}

bool decodeImageFile(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    if (path.size() >= 4 && (path.substr(path.size() - 4) == ".png" || path.substr(path.size() - 4) == ".PNG"))
        return decodePng(path, w, h, rgba);
    return decodeJpeg(path, w, h, rgba);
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

GpuTextureHandle uploadGL2D(const std::vector<ImgData>& chain, bool srgb) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    gl::TexStorage2D(GL_TEXTURE_2D, GLsizei(chain.size()), srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, chain[0].w, chain[0].h);
    for (size_t m = 0; m < chain.size(); m++) {
        glTexSubImage2D(GL_TEXTURE_2D, GLint(m), 0, 0, chain[m].w, chain[m].h, GL_RGBA, GL_UNSIGNED_BYTE, chain[m].rgba.data());
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    return reinterpret_cast<GpuTextureHandle>(uintptr_t(tex));
}

GpuTextureHandle uploadGL2DArray(const std::vector<std::vector<ImgData>>& chains, bool srgb) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D_ARRAY, tex);
    gl::TexStorage3D(GL_TEXTURE_2D_ARRAY, GLsizei(chains[0].size()), srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8,
                     chains[0][0].w, chains[0][0].h, GLsizei(chains.size()));
    for (size_t s = 0; s < chains.size(); s++) {
        for (size_t m = 0; m < chains[s].size(); m++) {
            gl::TexSubImage3D(GL_TEXTURE_2D_ARRAY, GLint(m), 0, 0, GLint(s),
                              chains[s][m].w, chains[s][m].h, 1, GL_RGBA, GL_UNSIGNED_BYTE, chains[s][m].rgba.data());
        }
    }
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    return reinterpret_cast<GpuTextureHandle>(uintptr_t(tex));
}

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

BackdropPair buildBackdrop(int id) {
    BackdropPair out;
    if (id <= 0 || id >= int(std::size(kBackdrops)) || !kBackdrops[id]) return out;
    ImgData col, msk;
    std::string base = "textures/backdrops/" + std::string(kBackdrops[id]);
    if (!decodeImageFile(macResourcePath(base + "_c.jpg"), col.w, col.h, col.rgba)) return out;
    bool hasMask = decodeImageFile(macResourcePath(base + "_m.jpg"), msk.w, msk.h, msk.rgba) && msk.w == col.w && msk.h == col.h;
    ImgData anim; anim.w = col.w; anim.h = col.h; anim.rgba.assign(col.rgba.size(), 0);
    for (size_t p = 0; p < size_t(col.w) * size_t(col.h); p++) {
        col.rgba[p * 4 + 3] = hasMask ? msk.rgba[p * 4] : 255;
        if (hasMask) { anim.rgba[p * 4] = msk.rgba[p * 4 + 1]; anim.rgba[p * 4 + 1] = msk.rgba[p * 4 + 2]; }
    }
    out.colour = uploadGL2D(mipChain(std::move(col), true), true);
    out.anim = uploadGL2D(mipChain(std::move(anim), false), false);
    return out;
}

BackdropPair& cachedBackdrop(int id) {
    static std::mutex lock;
    static std::map<int, BackdropPair> cache;
    std::lock_guard<std::mutex> hold(lock);
    auto it = cache.find(id);
    if (it == cache.end()) it = cache.emplace(id, buildBackdrop(id)).first;
    return it->second;
}

GpuTextureHandle buildTrees() {
    const int n = int(std::size(kTreeCards));
    std::vector<std::vector<ImgData>> chains;
    for (int l = 0; l < n; l++) {
        ImgData col, msk;
        std::string base = "textures/trees/" + std::string(kTreeCards[l].name);
        if (!decodeImageFile(macResourcePath(base + "_c.jpg"), col.w, col.h, col.rgba)) return nullptr;
        if (decodeImageFile(macResourcePath(base + "_m.jpg"), msk.w, msk.h, msk.rgba) && msk.w == col.w && msk.h == col.h)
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
    return uploadGL2DArray(chains, true);
}

GpuTextureHandle buildSigns() {
    const int n = int(std::size(kSignNames));
    std::vector<std::vector<ImgData>> chains;
    for (int l = 0; l < n; l++) {
        ImgData img;
        std::string p = "textures/signs/" + std::string(kSignNames[l]) + ".png";
        if (!decodeImageFile(macResourcePath(p), img.w, img.h, img.rgba)) return nullptr;
        chains.push_back(mipChain(std::move(img), true));
    }
    return uploadGL2DArray(chains, true);
}

} // namespace

// Shared resource resolver (reuses header name macResourcePath on non-Windows platforms).
std::string macResourcePath(const std::string& relPath) {
    if (relPath.rfind("textures/", 0) == 0) {
        if (const char* env = std::getenv("WP_TEXTURE_DIR"); env && *env) {
            std::string p = std::string(env) + "/" + relPath.substr(9);
            if (std::filesystem::exists(p)) return p;
        }
    }
    std::string besideExe = exeDir() + "/" + relPath;
    if (std::filesystem::exists(besideExe)) return besideExe;
    return relPath;
}

void Gpu::create(bool /*forceWarp*/) {
    gl::load();
}

void Gpu::destroy() {}

// ------------------------------------------------------------------ GpuMesh (OpenGL VBO/IBO)
// Note: OpenGL contexts are thread-affine! Since Library/Preparer can build meshes on worker threads
// while rendering runs on the main GL thread, we lazily upload CPU buffers on first bind in renderer_gl.cpp,
// storing raw CPU vertex/index payloads until the GL thread creates the VBO/IBO!
struct PendingMeshBuf {
    GLuint vb = 0, ib = 0;
    std::vector<Vertex> cpuV;
    std::vector<uint32_t> cpuI;
    bool uploaded = false;
};

void GpuMesh::upload(Gpu& /*gpu*/, const MeshData& d) {
    release();
    if (d.v.empty() || d.i.empty()) return;
    auto* pm = new PendingMeshBuf();
    pm->cpuV = d.v;
    pm->cpuI = d.i;
    vb = pm;
    ib = nullptr;
    count = uint32_t(d.i.size());
    MeshData tmp; tmp.v = d.v; tmp.computeBounds(); lo = tmp.lo; hi = tmp.hi;
    cutout = std::any_of(d.v.begin(), d.v.end(), [](const Vertex& x) { return x.c[3] == M_PHOTOTREE; });
}

void GpuMesh::release() {
    if (vb) {
        auto* pm = static_cast<PendingMeshBuf*>(vb);
        if (pm->vb) gl::DeleteBuffers(1, &pm->vb);
        if (pm->ib) gl::DeleteBuffers(1, &pm->ib);
        delete pm;
        vb = nullptr;
    }
    ib = nullptr; count = 0;
}

// Helper called exclusively on the OpenGL render thread before drawing a GpuMesh.
void ensureGLMeshUploaded(const GpuMesh* m, GLuint& outVB, GLuint& outIB) {
    auto* pm = static_cast<PendingMeshBuf*>(m->vb);
    if (!pm) { outVB = outIB = 0; return; }
    if (!pm->uploaded) {
        gl::GenBuffers(1, &pm->vb);
        gl::BindBuffer(GL_ARRAY_BUFFER, pm->vb);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(pm->cpuV.size() * sizeof(Vertex)), pm->cpuV.data(), GL_STATIC_DRAW);
        gl::GenBuffers(1, &pm->ib);
        gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, pm->ib);
        gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(pm->cpuI.size() * sizeof(uint32_t)), pm->cpuI.data(), GL_STATIC_DRAW);
        pm->cpuV.clear(); pm->cpuV.shrink_to_fit();
        pm->cpuI.clear(); pm->cpuI.shrink_to_fit();
        pm->uploaded = true;
    }
    outVB = pm->vb;
    outIB = pm->ib;
}

int textureLayerCount() { return kMatLayers; }
const char* textureLayerName(int layer) { return layer >= 0 && layer < kMatLayers ? kTextureLayers[layer] : "?"; }

void MaterialTextures::load(Gpu& /*g*/) {
    std::vector<std::vector<ImgData>> alb(kMatLayers), surf(kMatLayers);
    loaded = 0;
    for (int l = 0; l < kMatLayers; l++) {
        for (int k = 0; k < 2; k++) {
            ImgData img;
            std::string rel = std::string("textures/") + kTextureLayers[l] + (k == 0 ? "_a.jpg" : "_s.jpg");
            bool ok = decodeImageFile(macResourcePath(rel), img.w, img.h, img.rgba) && img.w == kMatSize && img.h == kMatSize;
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
    albedo = uploadGL2DArray(alb, true);
    surface = uploadGL2DArray(surf, false);
    layers = kMatLayers; size = kMatSize;
}

// Note: on Linux OpenGL, backdrop/tree/sign textures are created lazily on the render thread.
// World::prepare() may call backdropTexture() on a background thread without a GL context — guard against that!
TexView backdropTexture(Gpu& /*g*/, int id) {
    if (!SDL_GL_GetCurrentContext() || id <= 0) return nullptr;
    return cachedBackdrop(id).colour;
}
TexView backdropAnimTexture(Gpu& /*g*/, int id) {
    if (!SDL_GL_GetCurrentContext() || id <= 0) return nullptr;
    return cachedBackdrop(id).anim;
}
TexView treeCardsTexture(Gpu& /*g*/) {
    if (!SDL_GL_GetCurrentContext()) return nullptr;
    static std::mutex lock;
    static GpuTextureHandle tex = nullptr;
    static bool tried = false;
    std::lock_guard<std::mutex> hold(lock);
    if (!tried) { tried = true; tex = buildTrees(); }
    return tex;
}
const TreeCard* treeCards(int& count) { count = int(std::size(kTreeCards)); return kTreeCards; }
TexView signCardsTexture(Gpu& /*g*/) {
    if (!SDL_GL_GetCurrentContext()) return nullptr;
    static std::mutex lock;
    static GpuTextureHandle tex = nullptr;
    static bool tried = false;
    std::lock_guard<std::mutex> hold(lock);
    if (!tried) { tried = true; tex = buildSigns(); }
    return tex;
}

void writeImage(const std::wstring& path, int w, int h, const std::vector<uint8_t>& rgba, float jpegQuality) {
    std::string u8 = wstringToUtf8(path);
    bool jpg = u8.size() >= 4 && (u8.substr(u8.size() - 4) == ".jpg" || u8.substr(u8.size() - 4) == ".JPG");
    FILE* f = std::fopen(u8.c_str(), "wb");
    if (!f) throw std::runtime_error("Cannot open output image: " + u8);
    if (jpg) {
        jpeg_compress_struct cinfo{};
        jpeg_error_mgr jerr{};
        cinfo.err = jpeg_std_error(&jerr);
        jpeg_create_compress(&cinfo);
        jpeg_stdio_dest(&cinfo, f);
        cinfo.image_width = JDIMENSION(w); cinfo.image_height = JDIMENSION(h);
        cinfo.input_components = 3; cinfo.in_color_space = JCS_RGB;
        jpeg_set_defaults(&cinfo);
        jpeg_set_quality(&cinfo, int(std::clamp(jpegQuality, 0.1f, 1.f) * 100.f), TRUE);
        jpeg_start_compress(&cinfo, TRUE);
        std::vector<uint8_t> row(size_t(w) * 3);
        for (int y = 0; y < h; y++) {
            const uint8_t* src = &rgba[size_t(y) * size_t(w) * 4];
            for (int x = 0; x < w; x++) { row[x * 3] = src[x * 4]; row[x * 3 + 1] = src[x * 4 + 1]; row[x * 3 + 2] = src[x * 4 + 2]; }
            JSAMPROW rp = row.data();
            jpeg_write_scanlines(&cinfo, &rp, 1);
        }
        jpeg_finish_compress(&cinfo);
        jpeg_destroy_compress(&cinfo);
    } else {
        png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
        png_infop info = png_create_info_struct(png);
        if (setjmp(png_jmpbuf(png))) { png_destroy_write_struct(&png, &info); std::fclose(f); throw std::runtime_error("PNG write failed"); }
        png_init_io(png, f);
        png_set_IHDR(png, info, png_uint_32(w), png_uint_32(h), 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                     PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_write_info(png, info);
        std::vector<png_bytep> rows(static_cast<size_t>(h));
        for (int y = 0; y < h; y++) rows[size_t(y)] = const_cast<png_bytep>(&rgba[size_t(y) * size_t(w) * 4]);
        png_write_image(png, rows.data());
        png_write_end(png, nullptr);
        png_destroy_write_struct(&png, &info);
    }
    std::fclose(f);
}

bool readImage(const std::wstring& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    return decodeImageFile(wstringToUtf8(path), w, h, rgba);
}

} // namespace wp
