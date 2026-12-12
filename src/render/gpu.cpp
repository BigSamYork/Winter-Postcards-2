#include "gpu.hpp"
#include <d3dcompiler.h>
#include <fstream>
#include <sstream>

namespace wp {

void check(HRESULT hr, const char* what) {
    if (FAILED(hr)) {
        char buf[256]; snprintf(buf, sizeof buf, "%s failed (HRESULT 0x%08lX)", what, unsigned long(hr));
        throw std::runtime_error(buf);
    }
}

void Gpu::create(bool forceWarp) {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    auto tryCreate = [&](D3D_DRIVER_TYPE type, UINT extraFlags) {
        return D3D11CreateDevice(nullptr, type, nullptr, flags | extraFlags, want, 2, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    };
    HRESULT hr = E_FAIL;
#ifdef _DEBUG
    if (!forceWarp) hr = tryCreate(D3D_DRIVER_TYPE_HARDWARE, D3D11_CREATE_DEVICE_DEBUG);
    if (FAILED(hr) && !forceWarp) hr = tryCreate(D3D_DRIVER_TYPE_HARDWARE, 0);
    if (FAILED(hr)) { warp = true; hr = tryCreate(D3D_DRIVER_TYPE_WARP, D3D11_CREATE_DEVICE_DEBUG); }
    if (FAILED(hr)) hr = tryCreate(D3D_DRIVER_TYPE_WARP, 0);
#else
    if (!forceWarp) hr = tryCreate(D3D_DRIVER_TYPE_HARDWARE, 0);
    if (FAILED(hr)) { warp = true; hr = tryCreate(D3D_DRIVER_TYPE_WARP, 0); }
#endif
    check(hr, "D3D11CreateDevice");
    softwareAdapter = warp;
    ComPtr<IDXGIDevice> dxdev;
    if (SUCCEEDED(dev.As(&dxdev))) {
        ComPtr<IDXGIAdapter> ad;
        if (SUCCEEDED(dxdev->GetAdapter(&ad))) {
            DXGI_ADAPTER_DESC desc{};
            if (SUCCEEDED(ad->GetDesc(&desc))) {
                adapterName = desc.Description;
                dedicatedVramMB = size_t(desc.DedicatedVideoMemory / (1024ull * 1024ull));
                if (desc.VendorId == 0x1414 && desc.DeviceId == 0x008c) softwareAdapter = true; // Microsoft Basic Render Driver
            }
        }
    }
}

ComPtr<ID3DBlob> Gpu::compile(const std::string& src, const char* name, const char* entry, const char* profile) {
    ComPtr<ID3DBlob> code, errors;
    HRESULT hr = D3DCompile(src.data(), src.size(), name, nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, entry, profile,
                            D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(hr)) {
        std::string msg = std::string("Shader ") + name + ":" + entry + "\n";
        if (errors) msg.append((const char*)errors->GetBufferPointer(), errors->GetBufferSize());
        throw std::runtime_error(msg);
    }
    return code;
}

// The build compiles every entry point with fxc and embeds the bytecode as an RCDATA resource named after it
// (tools/build.ps1): compiling PS_Mesh at run time takes about 40 s. WP_SHADER_DIR (shader development) and a
// build without fxc compile from source instead.
static ComPtr<ID3DBlob> embeddedShader(const char* entry) {
    if (GetEnvironmentVariableA("WP_SHADER_DIR", nullptr, 0)) return nullptr;
    HRSRC r = FindResourceA(nullptr, entry, MAKEINTRESOURCEA(10));   // RT_RCDATA
    if (!r) return nullptr;
    const void* data = LockResource(LoadResource(nullptr, r)); DWORD size = SizeofResource(nullptr, r);
    ComPtr<ID3DBlob> b;
    if (!data || !size || FAILED(D3DCreateBlob(size, &b))) return nullptr;
    memcpy(b->GetBufferPointer(), data, size);
    return b;
}

ComPtr<ID3D11VertexShader> Gpu::vs(const std::string& src, const char* name, const char* entry, ComPtr<ID3DBlob>* blobOut) {
    auto b = embeddedShader(entry); if (!b) b = compile(src, name, entry, "vs_5_0");
    ComPtr<ID3D11VertexShader> s;
    check(dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &s), entry);
    if (blobOut) *blobOut = b;
    return s;
}

ComPtr<ID3D11PixelShader> Gpu::ps(const std::string& src, const char* name, const char* entry) {
    auto b = embeddedShader(entry); if (!b) b = compile(src, name, entry, "ps_5_0");
    ComPtr<ID3D11PixelShader> s;
    check(dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &s), entry);
    return s;
}

ComPtr<ID3D11Buffer> Gpu::buffer(UINT bytes, UINT bind, const void* data, bool dynamic, UINT structStride) {
    D3D11_BUFFER_DESC d{}; d.ByteWidth = bytes; d.BindFlags = bind;
    d.Usage = dynamic ? D3D11_USAGE_DYNAMIC : (data ? D3D11_USAGE_IMMUTABLE : D3D11_USAGE_DEFAULT);
    d.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    if (structStride) { d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; d.StructureByteStride = structStride; }
    D3D11_SUBRESOURCE_DATA init{data};
    ComPtr<ID3D11Buffer> b; check(dev->CreateBuffer(&d, data ? &init : nullptr, &b), "CreateBuffer");
    return b;
}

void Gpu::upload(ID3D11Buffer* b, const void* data, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE m{}; check(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "Map");
    memcpy(m.pData, data, bytes); ctx->Unmap(b, 0);
}

Target Gpu::color(int w, int h, DXGI_FORMAT fmt, int samples, bool srv, bool mips) {
    Target t; t.w = w; t.h = h; t.samples = samples; t.fmt = fmt;
    bool genMips = mips && samples == 1 && srv;
    D3D11_TEXTURE2D_DESC d{}; d.Width = UINT(w); d.Height = UINT(h); d.MipLevels = genMips ? 0u : 1u; d.ArraySize = 1; d.Format = fmt;
    d.SampleDesc.Count = UINT(samples); d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | (srv ? D3D11_BIND_SHADER_RESOURCE : 0);
    if (genMips) d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    check(dev->CreateTexture2D(&d, nullptr, &t.tex), "color target");
    D3D11_RENDER_TARGET_VIEW_DESC rtvd{}; rtvd.Format = fmt;
    rtvd.ViewDimension = samples > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D;
    check(dev->CreateRenderTargetView(t.tex.Get(), &rtvd, &t.rtv), "RTV");
    if (srv) {
        D3D11_SHADER_RESOURCE_VIEW_DESC srvd{}; srvd.Format = fmt;
        srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MostDetailedMip = 0;
        srvd.Texture2D.MipLevels = UINT(-1);
        check(dev->CreateShaderResourceView(t.tex.Get(), &srvd, &t.srv), "SRV");
    }
    return t;
}

Target Gpu::depth(int w, int h, int samples, bool srv, int slices) {
    Target t; t.w = w; t.h = h; t.samples = samples; t.fmt = DXGI_FORMAT_D32_FLOAT;
    D3D11_TEXTURE2D_DESC d{}; d.Width = UINT(w); d.Height = UINT(h); d.MipLevels = 1; d.ArraySize = UINT(slices);
    d.Format = srv ? DXGI_FORMAT_R32_TYPELESS : DXGI_FORMAT_D32_FLOAT; d.SampleDesc.Count = UINT(samples);
    d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL | (srv ? D3D11_BIND_SHADER_RESOURCE : 0);
    check(dev->CreateTexture2D(&d, nullptr, &t.tex), "depth target");
    if (slices == 1) {
        D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT;
        dv.ViewDimension = samples > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D;
        check(dev->CreateDepthStencilView(t.tex.Get(), &dv, &t.dsv), "DSV");
    }
    if (srv) {
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT;
        if (slices > 1) { sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY; sv.Texture2DArray.MipLevels = 1; sv.Texture2DArray.ArraySize = UINT(slices); }
        else { sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1; }
        check(dev->CreateShaderResourceView(t.tex.Get(), &sv, &t.srv), "depth SRV");
    }
    return t;
}

std::string shaderSource(const char* fileName, int resourceId) {
    char dir[MAX_PATH]{};
    if (GetEnvironmentVariableA("WP_SHADER_DIR", dir, MAX_PATH)) {
        std::ifstream f(std::string(dir) + "\\" + fileName, std::ios::binary);
        if (f) { std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
    }
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(resourceId), MAKEINTRESOURCEW(10)); // RT_RCDATA
    if (!r) throw std::runtime_error(std::string("Missing embedded shader ") + fileName);
    HGLOBAL g = LoadResource(nullptr, r);
    return std::string((const char*)LockResource(g), SizeofResource(nullptr, r));
}

} // namespace wp
