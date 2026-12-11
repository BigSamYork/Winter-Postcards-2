#pragma once
// Material texture layers: public-domain (CC0) scans and hand-made textures, prepared in GIMP
// (tools/gimp/make_textures.py, sources in textures/SOURCES.md). Two Texture2DArrays share one layer index:
//   albedo  (sRGB)  rgb colour (occlusion partly baked in)
//   surface (unorm) rg normal xy (OpenGL convention, +y up the image), b roughness
// The files are textures/<name>_a.jpg and textures/<name>_s.jpg. The layer order is kTextureLayers in
// textures.cpp, the T_* defines in shaders/scene.hlsl and the RCDATA ids in src/player.rc (albedo 300 + layer,
// surface 400 + layer). Keep all three in sync.
#include "gpu.hpp"

namespace wp {

struct MaterialTextures {
#ifdef _WIN32
    ComPtr<ID3D11ShaderResourceView> albedo, surface;
#else
    GpuTextureHandle albedo = nullptr, surface = nullptr;
#endif
    int layers = 0, size = 0, loaded = 0;
    // Loads every layer from the WP_TEXTURE_DIR folder if set (development), else from the executable's
    // resources. A missing layer is filled with a neutral grey, flat texture.
    void load(Gpu& gpu);
};

int textureLayerCount();
const char* textureLayerName(int layer);

} // namespace wp
