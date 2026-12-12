#pragma once
// Thin GPU wrapper: Direct3D 11 on Windows, Metal on macOS. Everything above this layer is API-agnostic.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <stdexcept>

namespace wp {
using Microsoft::WRL::ComPtr;

void check(HRESULT hr, const char* what);

struct Target {
    ComPtr<ID3D11Texture2D> tex;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11DepthStencilView> dsv;
    int w = 0, h = 0, samples = 1;
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
};

struct Gpu {
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    bool warp = false;
    bool softwareAdapter = false;
    size_t dedicatedVramMB = 0;
    std::wstring adapterName;
    void create(bool forceWarp);

    ComPtr<ID3DBlob> compile(const std::string& src, const char* name, const char* entry, const char* profile);
    ComPtr<ID3D11VertexShader> vs(const std::string& src, const char* name, const char* entry, ComPtr<ID3DBlob>* blobOut = nullptr);
    ComPtr<ID3D11PixelShader> ps(const std::string& src, const char* name, const char* entry);

    ComPtr<ID3D11Buffer> buffer(UINT bytes, UINT bind, const void* data = nullptr, bool dynamic = false, UINT structStride = 0);
    void upload(ID3D11Buffer* b, const void* data, size_t bytes);

    Target color(int w, int h, DXGI_FORMAT fmt, int samples = 1, bool srv = true, bool mips = false);
    Target depth(int w, int h, int samples = 1, bool srv = false, int slices = 1);
};

// Loads a shader source: from the WP_SHADER_DIR folder if set (development),
// else from the RCDATA resource embedded in the executable.
std::string shaderSource(const char* fileName, int resourceId);

} // namespace wp
#else
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>

namespace wp {

// Opaque retained Metal object handles (bridged in src/macos/*.mm).
using GpuTextureHandle = void*;
using GpuBufferHandle = void*;

struct Target {
    GpuTextureHandle tex = nullptr;
    int w = 0, h = 0, samples = 1;
    unsigned fmt = 0;
};

struct Gpu {
    void* device = nullptr;  // id<MTLDevice>
    void* queue = nullptr;   // id<MTLCommandQueue>
    void* library = nullptr; // id<MTLLibrary>
    bool warp = false;
    void create(bool forceWarp = false);
    void destroy();
};

// Resolves a resource path inside the macOS .app bundle Resources directory (or WP_TEXTURE_DIR / local fallback).
std::string macResourcePath(const std::string& relPath);

} // namespace wp
#endif
