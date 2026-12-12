#include "renderer.hpp"
#include <cstring>
#include <algorithm>

namespace wp {

namespace {
struct alignas(16) SceneCB {
    float viewProj[16], invViewProj[16], shadowVP[2][16];
    float camPos[4], sunDir[4], sunColor[4], skyAmb[4], groundAmb[4], rimColor[4], fogColor[4], fogParams[4], screen[4], lensP[4];
    float lightPos[kMaxLights][4], lightCol[kMaxLights][4];
    float counts[4];
    float skyZenith[4], skyHorizon[4], skyHaze[4], skySunDir[4], skySunCol[4], skyMoonDir[4], skyAurora[4], skyMisc[4];
    float skyMeteorA[4], skyMeteorB[4];
    float backdropA[4], backdropB[4], backdropC[4];   // photo backdrop: x0, y0, scale, on; rgb gain, sun; card focal, horizon
};
struct alignas(16) PostCB { float texel[4], grade0[4], grade1[4], lift[4], gain[4], dof[4], frame[4], transitionExtra[4]; };
static_assert(sizeof(SceneCB) % 16 == 0, "SceneCB must be 16-byte aligned");
static_assert(sizeof(PostCB) == 8 * 16, "PostCB must match cbuffer Post (8 float4 rows)");
static float wrapShaderTime(double t) { double w = std::fmod(t, 3600.0); return float(w < 0 ? w + 3600.0 : w); }
struct GpuInstance { float r[3][4]; float tint[4]; float mat[4]; };
struct GpuParticle { float posSize[4]; float col[4]; float kind[4]; };

void put(float* d, const M4& m) { M4 t = m.transposed(); memcpy(d, t.m, 64); }
void put4(float* d, V3 v, float w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; }

// General 4x4 inverse (for the sky ray reconstruction).
M4 inverse4(const M4& a) {
    const float* m = &a.m[0][0]; float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    M4 r; float* o = &r.m[0][0]; for (int i = 0; i < 16; i++) o[i] = inv[i] / det; return r;
}
} // namespace

M4 lensProjection(const Lens& l, float nearZ) {
    M4 p; p.m[0][0] = l.focal / 640.f; p.m[1][1] = l.focal / 300.f; p.m[1][2] = -(300.f - l.horizon) / 300.f;
    p.m[2][2] = 0; p.m[2][3] = nearZ; p.m[3][2] = -1; p.m[3][3] = 0; return p;
}
M4 lensView(const Lens& l) {
    V3 eye = l.pos + V3{0, l.eye, 0};
    M4 cam = M4::translate(eye) * M4::rotate(Q::ry(l.yaw) * Q::rx(l.pitch));
    return inverseAffine(cam);
}

void Renderer::init(Gpu& g, int width, int height, int msaa) {
    gpu = &g; samples = msaa; auto& d = *g.dev.Get();
    std::string scene = shaderSource("scene.hlsl", 101), post = shaderSource("post.hlsl", 102);
    ComPtr<ID3DBlob> meshBlob, partBlob;
    vsMesh = g.vs(scene, "scene.hlsl", "VS_Mesh", &meshBlob); psMesh = g.ps(scene, "scene.hlsl", "PS_Mesh");
    psDepthClip = g.ps(scene, "scene.hlsl", "PS_DepthClip");
    vsShadow = g.vs(scene, "scene.hlsl", "VS_Shadow");
    vsSky = g.vs(scene, "scene.hlsl", "VS_Sky"); psSky = g.ps(scene, "scene.hlsl", "PS_Sky");
    vsSnow = g.vs(scene, "scene.hlsl", "VS_Snow"); psSnow = g.ps(scene, "scene.hlsl", "PS_Snow");
    vsPart = g.vs(scene, "scene.hlsl", "VS_Part", &partBlob); psPart = g.ps(scene, "scene.hlsl", "PS_Part");
    vsFull = g.vs(post, "post.hlsl", "VS_Full");
    psPrefilter = g.ps(post, "post.hlsl", "PS_Prefilter"); psDown = g.ps(post, "post.hlsl", "PS_Down"); psUp = g.ps(post, "post.hlsl", "PS_Up");
    psDof = g.ps(post, "post.hlsl", "PS_Dof"); psComposite = g.ps(post, "post.hlsl", "PS_Composite"); psBlend = g.ps(post, "post.hlsl", "PS_Blend");

    D3D11_INPUT_ELEMENT_DESC ml[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDWEIGHT", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"INST", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"INST", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"INST", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"INST", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"INST", 4, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 64, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
    check(d.CreateInputLayout(ml, 10, meshBlob->GetBufferPointer(), meshBlob->GetBufferSize(), &meshLayout), "mesh layout");
    D3D11_INPUT_ELEMENT_DESC pl[] = {
        {"PPOS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"PCOL", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"PKIND", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
    check(d.CreateInputLayout(pl, 3, partBlob->GetBufferPointer(), partBlob->GetBufferSize(), &partLayout), "particle layout");

    sceneCB = g.buffer(sizeof(SceneCB), D3D11_BIND_CONSTANT_BUFFER, nullptr, true);
    postCB = g.buffer(sizeof(PostCB), D3D11_BIND_CONSTANT_BUFFER, nullptr, true);
    drawLightsCB = g.buffer(sizeof(drawLightsSent) * 4, D3D11_BIND_CONSTANT_BUFFER, nullptr, true);
    drawLightsKnown = false;

    D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
    sd.BorderColor[0] = sd.BorderColor[1] = sd.BorderColor[2] = sd.BorderColor[3] = 1; sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL; sd.MaxLOD = D3D11_FLOAT32_MAX;
    check(d.CreateSamplerState(&sd, &cmpSampler), "shadow sampler");
    D3D11_SAMPLER_DESC ls{}; ls.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; ls.AddressU = ls.AddressV = ls.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; ls.MaxLOD = D3D11_FLOAT32_MAX;
    check(d.CreateSamplerState(&ls, &linSampler), "linear sampler");
    createMaterialSampler();
    matTex.load(g);
    textures = GetEnvironmentVariableA("WP_NO_TEXTURES", nullptr, 0) == 0;

    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; rd.MultisampleEnable = TRUE;
    check(d.CreateRasterizerState(&rd, &rsSolid), "raster");
    rd.ScissorEnable = TRUE; check(d.CreateRasterizerState(&rd, &rsScissor), "scissor raster"); rd.ScissorEnable = FALSE;
    rd.DepthBias = 800; rd.SlopeScaledDepthBias = 2.0f; rd.DepthBiasClamp = 0.01f; rd.MultisampleEnable = FALSE;
    check(d.CreateRasterizerState(&rd, &rsShadow), "shadow raster");

    D3D11_DEPTH_STENCIL_DESC dd{}; dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;
    check(d.CreateDepthStencilState(&dd, &dsWrite), "ds write");
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; check(d.CreateDepthStencilState(&dd, &dsRead), "ds read");
    dd.DepthEnable = FALSE; check(d.CreateDepthStencilState(&dd, &dsOff), "ds off");
    dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    check(d.CreateDepthStencilState(&dd, &dsShadow), "ds shadow");

    D3D11_BLEND_DESC bd{}; bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    check(d.CreateBlendState(&bd, &bsOpaque), "blend opaque");
    auto& rt = bd.RenderTarget[0]; rt.BlendEnable = TRUE; rt.SrcBlend = D3D11_BLEND_ONE; rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ZERO; rt.DestBlendAlpha = D3D11_BLEND_ONE; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE;
    check(d.CreateBlendState(&bd, &bsPremul), "blend premul");
    rt.DestBlend = D3D11_BLEND_ONE; check(d.CreateBlendState(&bd, &bsAdd), "blend add");

    createShadowTargets();
    resize(width, height);
}

void Renderer::createMaterialSampler() {
    wrapSampler.Reset();
    D3D11_SAMPLER_DESC ws{};
    if (quality == Quality::Low) {
        ws.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        ws.MaxAnisotropy = 1;
    } else {
        ws.Filter = D3D11_FILTER_ANISOTROPIC;
        ws.MaxAnisotropy = quality == Quality::High ? 16 : 8;
    }
    ws.AddressU = ws.AddressV = ws.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    ws.MaxLOD = D3D11_FLOAT32_MAX;
    check(gpu->dev->CreateSamplerState(&ws, &wrapSampler), "material sampler");
}

void Renderer::createShadowTargets() {
    auto& d = *gpu->dev.Get();
    hasFrozenShadow = false;
    shadow = Target{}; shadowFrozen = Target{};
    shadowDsv[0].Reset(); shadowDsv[1].Reset();
    D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = UINT(shadowSize); td.MipLevels = 1; td.ArraySize = 2; td.Format = DXGI_FORMAT_R32_TYPELESS;
    td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    check(d.CreateTexture2D(&td, nullptr, &shadow.tex), "shadow tex");
    D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    sv.Texture2DArray.MipLevels = 1; sv.Texture2DArray.ArraySize = 2; check(d.CreateShaderResourceView(shadow.tex.Get(), &sv, &shadow.srv), "shadow srv");
    shadow.w = shadow.h = shadowSize;
    for (int k = 0; k < 2; k++) {
        D3D11_DEPTH_STENCIL_VIEW_DESC dv{}; dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
        dv.Texture2DArray.FirstArraySlice = UINT(k); dv.Texture2DArray.ArraySize = 1;
        check(d.CreateDepthStencilView(shadow.tex.Get(), &dv, &shadowDsv[k]), "shadow dsv");
    }
    // Frozen shadow copy for outgoing cards after t > 0.6 during a fade.
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    check(d.CreateTexture2D(&td, nullptr, &shadowFrozen.tex), "shadow frozen tex");
    check(d.CreateShaderResourceView(shadowFrozen.tex.Get(), &sv, &shadowFrozen.srv), "shadow frozen srv");
    shadowFrozen.w = shadowFrozen.h = shadowSize;
}

void Renderer::warmQualityShaders() {
    if (!psMeshLow || !psMeshHigh) {
        std::string scene = shaderSource("scene.hlsl", 101);
        if (!psMeshLow) psMeshLow = gpu->ps(scene, "scene.hlsl", "PS_MeshLow");
        if (!psMeshHigh) psMeshHigh = gpu->ps(scene, "scene.hlsl", "PS_MeshHigh");
    }
}

void Renderer::setQuality(Quality q) {
    if (q == quality && shadow.tex && wrapSampler) return;
    quality = q;
    if (q == Quality::Low && !psMeshLow) {
        std::string scene = shaderSource("scene.hlsl", 101);
        psMeshLow = gpu->ps(scene, "scene.hlsl", "PS_MeshLow");
    } else if (q == Quality::High && !psMeshHigh) {
        std::string scene = shaderSource("scene.hlsl", 101);
        psMeshHigh = gpu->ps(scene, "scene.hlsl", "PS_MeshHigh");
    }
    int newSamples = 4;
    if (q == Quality::Low) newSamples = 1;
    else if (q == Quality::High) {
        UINT qc = 0, qd = 0;
        if (SUCCEEDED(gpu->dev->CheckMultisampleQualityLevels(DXGI_FORMAT_R16G16B16A16_FLOAT, 8, &qc)) &&
            SUCCEEDED(gpu->dev->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT, 8, &qd)) && qc > 0 && qd > 0)
            newSamples = 8;
        else newSamples = 4;
    }
    int newShadow = q == Quality::Low ? 1024 : (q == Quality::High ? 4096 : 2048);
    createMaterialSampler();
    if (newShadow != shadowSize || !shadow.tex) {
        shadowSize = newShadow;
        createShadowTargets();
    }
    samples = newSamples;
    if (W > 0 && H > 0) createTargets();
}

void Renderer::resize(int width, int height) { if (width <= 0 || height <= 0) return; W = width; H = height; createTargets(); }

void Renderer::createTargets() {
    auto& g = *gpu;
    hasFrozenShadow = false; hasFrozenRefl = false;
    hdrMS = samples > 1 ? g.color(W, H, DXGI_FORMAT_R16G16B16A16_FLOAT, samples, false) : Target{};
    depthMS = g.depth(W, H, samples);
    hdr = g.color(W, H, DXGI_FORMAT_R16G16B16A16_FLOAT, 1);
    const int rw = quality == Quality::High ? W : (quality == Quality::Low ? 4 : std::max(W / 2, 1));
    const int rh = quality == Quality::High ? H : (quality == Quality::Low ? 4 : std::max(H / 2, 1));
    const bool reflMips = (quality == Quality::High);
    reflection = g.color(rw, rh, DXGI_FORMAT_R16G16B16A16_FLOAT, 1, true, reflMips);
    reflFrozen = g.color(rw, rh, DXGI_FORMAT_R16G16B16A16_FLOAT, 1, true, reflMips);
    reflDepth = g.depth(rw, rh, 1);
    for (auto& l : ldr) l = g.color(W, H, DXGI_FORMAT_R8G8B8A8_UNORM, 1);
    blendOut = g.color(W, H, DXGI_FORMAT_R8G8B8A8_UNORM, 1);
    wipeTex = g.color(W, H, DXGI_FORMAT_R8G8B8A8_UNORM, 1);
    dofT = g.color(std::max(W / 2, 1), std::max(H / 2, 1), DXGI_FORMAT_R16G16B16A16_FLOAT, 1);
    int bw = W / 2, bh = H / 2;
    for (auto& b : bloom) { b = g.color(std::max(bw, 1), std::max(bh, 1), DXGI_FORMAT_R16G16B16A16_FLOAT, 1); bw /= 2; bh /= 2; }
}

void Renderer::ensureInstances(size_t n) {
    if (n <= instanceCap) return;
    instanceCap = std::max<size_t>(n * 3 / 2, 1024);
    instanceVB = gpu->buffer(UINT(instanceCap * sizeof(GpuInstance)), D3D11_BIND_VERTEX_BUFFER, nullptr, true);
}
void Renderer::ensureBones(size_t n) {
    if (n <= boneCap && boneBuf) return;
    boneCap = std::max<size_t>(n * 3 / 2, 4096);
    boneBuf = gpu->buffer(UINT(boneCap * 48), D3D11_BIND_SHADER_RESOURCE, nullptr, true, 16);
    D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_UNKNOWN; sv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    sv.Buffer.FirstElement = 0; sv.Buffer.NumElements = UINT(boneCap * 3);
    boneSRV.Reset(); check(gpu->dev->CreateShaderResourceView(boneBuf.Get(), &sv, &boneSRV), "bone srv");
}

void Renderer::setDrawLights(const FrameDesc& f, const std::vector<int>& order, size_t start, size_t end, bool everyLight) {
    uint32_t list[kMaxLights + 1] = {};
    if (everyLight) list[0] = 0xffffffffu;
    else {
        const size_t nl = std::min<size_t>(f.lights.size(), size_t(kMaxLights));
        uint32_t n = 0;
        for (size_t q = start; q < end && !everyLight; q++) if (drawBound[q * 4 + 3] < 0) everyLight = true;
        if (everyLight) list[0] = 0xffffffffu;
        else for (size_t i = 0; i < nl; i++) {
            const PointLight& L = f.lights[i];
            for (size_t q = start; q < end; q++) {
                const float* s = &drawBound[q * 4];
                float dx = L.pos.x - s[0], dy = L.pos.y - s[1], dz = L.pos.z - s[2], r = L.radius + s[3];
                if (dx * dx + dy * dy + dz * dz <= r * r) { list[1 + n++] = uint32_t(i); break; }
            }
        }
        if (!everyLight) list[0] = n;
    }
    const size_t used = list[0] == 0xffffffffu ? 1 : 1 + list[0];
    if (drawLightsKnown && memcmp(list, drawLightsSent, used * sizeof(uint32_t)) == 0) return;
    uint32_t rows[kMaxLights + 1][4] = {};
    for (int r = 0; r < kMaxLights + 1; r++) rows[r][0] = list[r];
    gpu->upload(drawLightsCB.Get(), rows, sizeof rows);
    memcpy(drawLightsSent, list, sizeof list);
    drawLightsKnown = true;
}

void Renderer::drawMeshes(const FrameDesc& f, const std::vector<int>& order, bool depthOnly, const std::vector<char>* vis, PassStat* stat, bool lightLists) {
    auto* c = gpu->ctx.Get();
    c->IASetInputLayout(meshLayout.Get()); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(vsMesh.Get(), nullptr, 0);
    UINT stride[2] = {sizeof(Vertex), sizeof(GpuInstance)}, off[2] = {0, 0};
    auto shown = [&](size_t i) { return !vis || (*vis)[i]; };
    size_t k = 0;
    while (k < order.size()) {
        if (!shown(k)) { k++; continue; }
        // Contiguous run of one mesh with the same dither state; instances were uploaded in this order.
        const DrawItem& d0 = f.draws[size_t(order[k])]; const GpuMesh* m = d0.mesh; bool dither = d0.inst.alpha < .999f; size_t start = k;
        while (k < order.size() && shown(k) && f.draws[size_t(order[k])].mesh == m && (f.draws[size_t(order[k])].inst.alpha < .999f) == dither) k++;
        ID3D11PixelShader* meshPs = quality == Quality::Low ? psMeshLow.Get()
                                  : quality == Quality::High ? psMeshHigh.Get()
                                                             : psMesh.Get();
        c->PSSetShader(depthOnly ? (dither || m->cutout ? psDepthClip.Get() : nullptr) : meshPs, nullptr, 0);
        if (!depthOnly) {
            setDrawLights(f, order, start, k, !lightLists);
            c->PSSetConstantBuffers(2, 1, drawLightsCB.GetAddressOf());
        }
        ID3D11Buffer* vbs[2] = {m->vb, instanceVB.Get()};
        c->IASetVertexBuffers(0, 2, vbs, stride, off);
        c->IASetIndexBuffer(m->ib, DXGI_FORMAT_R32_UINT, 0);
        c->DrawIndexedInstanced(m->count, UINT(k - start), 0, 0, UINT(start));
        if (stat) {
            stat->draws++; stat->tris += size_t(m->count / 3) * (k - start); stat->lampTris += size_t(m->lampCount / 3) * (k - start);
            if (!depthOnly) {
                double nl = drawLightsSent[0] == 0xffffffffu ? double(std::min<size_t>(f.lights.size(), size_t(kMaxLights))) : double(drawLightsSent[0]);
                stat->lightTris += nl * double(m->count / 3) * double(k - start);
            }
        }
    }
}

void Renderer::fullscreen(ID3D11PixelShader* ps, Target& dst, ID3D11ShaderResourceView* const* srvs, int nsrv, bool additive) {
    auto* c = gpu->ctx.Get();
    ID3D11ShaderResourceView* none[3] = {};
    c->PSSetShaderResources(0, 3, none);
    c->OMSetRenderTargets(1, dst.rtv.GetAddressOf(), nullptr);
    D3D11_VIEWPORT vp{0, 0, float(dst.w), float(dst.h), 0, 1}; c->RSSetViewports(1, &vp);
    c->OMSetBlendState(additive ? bsAdd.Get() : bsOpaque.Get(), nullptr, 0xffffffff);
    c->OMSetDepthStencilState(dsOff.Get(), 0);
    c->IASetInputLayout(nullptr); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(vsFull.Get(), nullptr, 0); c->PSSetShader(ps, nullptr, 0);
    c->PSSetShaderResources(0, UINT(nsrv), srvs);
    c->Draw(3, 0);
    c->PSSetShaderResources(0, 3, none);
}

void Renderer::stamp(int i) {
    if (!profiling) return;
    if (!qDisjoint) {
        D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; check(gpu->dev->CreateQuery(&d, &qDisjoint), "disjoint query");
        d.Query = D3D11_QUERY_TIMESTAMP; for (auto& q : qStamp) check(gpu->dev->CreateQuery(&d, &q), "timestamp query");
    }
    gpu->ctx->End(qStamp[i].Get());
}

void Renderer::render(const FrameDesc& f, int slot, uint32_t frameIndex, RenderReuse reuse) {
    auto* c = gpu->ctx.Get();
    if (profiling) { stamp(0); c->Begin(qDisjoint.Get()); stamp(0); }
    for (auto& ps : passStats) ps = {};
    // Sort draws by (dither, mesh) so instanced runs share state; shadow casters are picked via instance order.
    std::vector<int> order(f.draws.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const DrawItem &x = f.draws[size_t(a)], &y = f.draws[size_t(b)];
        bool dx = x.inst.alpha < .999f, dy = y.inst.alpha < .999f;
        return dx != dy ? dy : x.mesh < y.mesh;
    });
    ensureInstances(order.size() + 1);
    {
        std::vector<GpuInstance> inst(order.size());
        for (size_t k = 0; k < order.size(); k++) {
            const auto& d = f.draws[size_t(order[k])].inst; auto& g = inst[k];
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) g.r[r][q] = d.world.m[r][q];
            g.tint[0] = d.tint.x; g.tint[1] = d.tint.y; g.tint[2] = d.tint.z; g.tint[3] = d.alpha;
            g.mat[0] = float(d.material); g.mat[1] = float(d.boneOffset); g.mat[2] = d.emissive; g.mat[3] = d.variation;
        }
        if (!inst.empty()) gpu->upload(instanceVB.Get(), inst.data(), inst.size() * sizeof(GpuInstance));
    }
    ensureBones(f.bones.size() + 1);
    if (!f.bones.empty()) {
        std::vector<float> rows(f.bones.size() * 12);
        for (size_t b = 0; b < f.bones.size(); b++) for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) rows[b * 12 + r * 4 + q] = f.bones[b].m[r][q];
        gpu->upload(boneBuf.Get(), rows.data(), rows.size() * 4);
    }

    // ---- matrices
    const float nearZ = 0.08f;
    M4 view = lensView(f.lens), proj = lensProjection(f.lens, nearZ), vp = proj * view;
    V3 eye = f.lens.pos + V3{0, f.lens.eye, 0};
    V3 L = normalize(f.sunDir);
    auto lightVP = [&](V3 focus, float R) {
        M4 lv = M4::lookAt(focus + L * (R * 3), focus, std::fabs(L.y) > .95f ? V3{0, 0, 1} : V3{0, 1, 0});
        return M4::ortho(-R, R, -R, R, 0.1f, R * 6) * lv;
    };
    const float nearR = quality == Quality::Low ? std::max(f.shadowRadius * 1.35f, 28.f) : f.shadowRadius;
    M4 svp[2] = {lightVP(f.shadowFocus, nearR), lightVP(f.shadowFarFocus, f.shadowFarRadius)};
    const bool reflActive = f.reflections && quality != Quality::Low;
    const bool wantFrozen = (reuse == RenderReuse::Frozen);
    const bool useFrozenShadow = wantFrozen && hasFrozenShadow;
    const bool useFrozenRefl = wantFrozen && (!reflActive || hasFrozenRefl);
    const bool captureShadow = (reuse == RenderReuse::Capture) || (wantFrozen && !hasFrozenShadow);
    const bool captureRefl = (reuse == RenderReuse::Capture) || (wantFrozen && reflActive && !hasFrozenRefl);
    if (useFrozenShadow) { svp[0] = frozenSvp[0]; svp[1] = frozenSvp[1]; }

    // Culling: a world-space bounding sphere per instance (in upload order) tested against each pass's frustum.
    // A skinned actor's vertex is a weighted blend of its bind position carried by up to four of its 17 bones, so it
    // lies inside the box around the mesh's bind box carried by each bone in turn (padded for byte-rounded weights).
    struct Sphere { V3 c; float r; bool smallCull = false; };
    std::vector<Sphere> bound(order.size());
    for (size_t k = 0; k < order.size(); k++) {
        const DrawItem& d = f.draws[size_t(order[k])]; const M4& w = d.inst.world;
        if (d.inst.boneOffset >= 0) {
            const size_t off = size_t(d.inst.boneOffset);
            if (off + 17 > f.bones.size()) { bound[k] = {{}, -1, false}; continue; }
            V3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
            for (size_t b = 0; b < 17; b++) for (int q = 0; q < 8; q++) {
                V3 p = w.point(f.bones[off + b].point({q & 1 ? d.mesh->hi.x : d.mesh->lo.x, q & 2 ? d.mesh->hi.y : d.mesh->lo.y, q & 4 ? d.mesh->hi.z : d.mesh->lo.z}));
                lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
            }
            V3 mid = (lo + hi) * .5f;
            bound[k] = {mid, length(hi - lo) * .5f + .1f + .01f * length(mid), false};
            continue;
        }
        float sx = length(V3{w.m[0][0], w.m[1][0], w.m[2][0]}), sy = length(V3{w.m[0][1], w.m[1][1], w.m[2][1]}), sz = length(V3{w.m[0][2], w.m[1][2], w.m[2][2]});
        V3 bc = w.point((d.mesh->lo + d.mesh->hi) * .5f);
        float br = length(d.mesh->hi - d.mesh->lo) * .5f * std::max(sx, std::max(sy, sz));
        bool tiny = false;
        if (quality == Quality::Low && br > 0.f && br < 3.5f && !d.mesh->reflective) {
            float dist = length(bc - eye);
            if (dist > 14.f && (2.f * br * f.lens.focal / std::max(dist, .5f)) < 2.2f) tiny = true;
        }
        bound[k] = {bc, br, tiny};
    }
    drawBound.resize(order.size() * 4);
    for (size_t k = 0; k < order.size(); k++) {
        // Padded for vertex-shader displacement (ocean and river swells on water meshes, the miniature boil).
        const float pad = f.draws[size_t(order[k])].mesh->reflective ? 3.f : .5f;
        drawBound[k * 4] = bound[k].c.x; drawBound[k * 4 + 1] = bound[k].c.y; drawBound[k * 4 + 2] = bound[k].c.z;
        drawBound[k * 4 + 3] = bound[k].r < 0 ? -1.f : bound[k].r + pad;
    }
    auto cullMask = [&](const M4& m, std::vector<char>& vis) {
        float pl[6][4]; const float sg[6] = {1, -1, 1, -1, 0, -1}; const int ax[6] = {0, 0, 1, 1, 2, 2};
        for (int p = 0; p < 6; p++) for (int q = 0; q < 4; q++) pl[p][q] = (p == 4 ? 0.f : m.m[3][q]) + sg[p] * m.m[ax[p]][q] + (p == 4 ? m.m[2][q] : 0.f);
        // Normalize each plane once; drop degenerate ones (the infinite reversed-z projection has no far plane).
        int np = 0;
        for (int p = 0; p < 6; p++) {
            float n = std::sqrt(pl[p][0] * pl[p][0] + pl[p][1] * pl[p][1] + pl[p][2] * pl[p][2]);
            if (n < 1e-6f) continue;
            for (int q = 0; q < 4; q++) pl[np][q] = pl[p][q] / n;
            np++;
        }
        vis.assign(order.size(), 1);
        for (size_t k = 0; k < order.size(); k++) {
            const Sphere& s = bound[k];
            if (s.smallCull) { vis[k] = 0; continue; }
            if (s.r < 0) continue;
            for (int p = 0; p < np; p++)
                if (pl[p][0] * s.c.x + pl[p][1] * s.c.y + pl[p][2] * s.c.z + pl[p][3] < -s.r) { vis[k] = 0; break; }
        }
    };

    SceneCB cb{};
    ID3D11ShaderResourceView* backdropSRV = f.backdrop.id > 0 ? backdropTexture(*gpu, f.backdrop.id) : nullptr;
    auto fillCB = [&](const M4& viewProj, V3 cam, bool reflectPass) {
        put(cb.viewProj, viewProj); put(cb.invViewProj, inverse4(viewProj)); put(cb.shadowVP[0], svp[0]); put(cb.shadowVP[1], svp[1]);
        put4(cb.camPos, cam, wrapShaderTime(f.time)); put4(cb.sunDir, L, float(int(f.style)));
        put4(cb.sunColor, f.sunColor, f.flicker); put4(cb.skyAmb, f.skyAmbient, f.stepTime); put4(cb.groundAmb, f.groundAmbient, f.snowfall);
        put4(cb.rimColor, f.rimColor, f.wind); put4(cb.fogColor, f.fog.color, f.fog.density);
        cb.fogParams[0] = f.fog.heightFalloff; cb.fogParams[1] = f.fog.startDist; cb.fogParams[2] = f.waterLevel; cb.fogParams[3] = reflectPass ? 1.f : 0.f;
        cb.screen[0] = float(reflectPass ? reflection.w : W); cb.screen[1] = float(reflectPass ? reflection.h : H); cb.screen[2] = 1.f / W; cb.screen[3] = 1.f / H;
        cb.lensP[0] = f.lens.focal; cb.lensP[1] = f.lens.horizon; cb.lensP[2] = f.lens.eye; cb.lensP[3] = reflActive ? 1.f : 0.f;
        size_t nl = std::min<size_t>(f.lights.size(), size_t(kMaxLights));
        for (size_t i = 0; i < nl; i++) { put4(cb.lightPos[i], f.lights[i].pos, f.lights[i].radius); put4(cb.lightCol[i], f.lights[i].color, f.lights[i].flicker); }
        cb.counts[0] = float(nl); cb.counts[2] = 1; cb.counts[3] = textures && matTex.loaded > 0 ? 1.f : 0.f;
        const auto& s = f.sky;
        put4(cb.skyZenith, s.zenith, s.sunSize); put4(cb.skyHorizon, s.horizon, s.sunGlow); put4(cb.skyHaze, s.groundHaze, s.moon);
        put4(cb.skySunDir, normalize(s.sunDir), s.stars); put4(cb.skySunCol, s.sunColor, s.aurora); put4(cb.skyMoonDir, normalize(s.moonDir), s.clouds);
        put4(cb.skyAurora, s.auroraColor, s.cloudShade);
        cb.skyMisc[0] = s.meteor; cb.skyMisc[1] = s.milkyWay; cb.skyMisc[2] = wrapShaderTime(f.fluidTime > 0 ? double(f.fluidTime) : f.time);
        cb.skyMisc[3] = float(int(quality));
        put4(cb.skyMeteorA, s.meteorStart, s.meteorBright);
        put4(cb.skyMeteorB, s.meteorEnd, s.meteorTint);
        const auto& bd = f.backdrop;
        cb.backdropA[0] = bd.x0; cb.backdropA[1] = bd.y0; cb.backdropA[2] = bd.scale; cb.backdropA[3] = backdropSRV ? 1.f : 0.f;
        put4(cb.backdropB, bd.tint * (bd.exposure / std::max(f.post.exposure, 1e-3f)), bd.sun);
        cb.backdropC[0] = bd.focal > 0 ? bd.focal : f.lens.focal; cb.backdropC[1] = bd.focal > 0 ? bd.horizon : f.lens.horizon;
        cb.backdropC[2] = bd.saturation; cb.backdropC[3] = 1.f / float(shadowSize);
        gpu->upload(sceneCB.Get(), &cb, sizeof cb);
    };

    ID3D11ShaderResourceView* nullSRV[3] = {};
    c->VSSetConstantBuffers(0, 1, sceneCB.GetAddressOf()); c->PSSetConstantBuffers(0, 1, sceneCB.GetAddressOf());
    c->VSSetShaderResources(0, 1, boneSRV.GetAddressOf());
    ID3D11SamplerState* samps[3] = {cmpSampler.Get(), linSampler.Get(), wrapSampler.Get()};
    c->PSSetSamplers(0, 3, samps);
    c->PSSetShaderResources(0, 3, nullSRV);
    ID3D11ShaderResourceView* texSRV[6] = {matTex.albedo.Get(), matTex.surface.Get(), backdropSRV, treeCardsTexture(*gpu),
                                           f.backdrop.id > 0 ? backdropAnimTexture(*gpu, f.backdrop.id) : nullptr,
                                           signCardsTexture(*gpu)};
    c->PSSetShaderResources(3, 6, texSRV);

    // ---- shadow cascades (casters only)
    std::vector<char> visMask;
    if (!useFrozenShadow) {
        c->RSSetState(rsShadow.Get()); c->OMSetDepthStencilState(dsShadow.Get(), 0); c->OMSetBlendState(bsOpaque.Get(), nullptr, 0xffffffff);
        c->IASetInputLayout(meshLayout.Get()); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->VSSetShader(vsShadow.Get(), nullptr, 0); c->PSSetShader(nullptr, nullptr, 0);
        UINT stride[2] = {sizeof(Vertex), sizeof(GpuInstance)}, off[2] = {0, 0};
        std::vector<int> casters; casters.reserve(order.size());
        const int numCascades = quality == Quality::Low ? 1 : 2;
        for (int k = 0; k < numCascades; k++) {
            // Casters inside this cascade's box (instance index == position in sorted order).
            cullMask(svp[k], visMask);
            casters.clear();
            for (size_t q = 0; q < order.size(); q++) if (visMask[q] && f.draws[size_t(order[q])].shadow) casters.push_back(int(q));
            ID3D11DepthStencilView* dsv = shadowDsv[k].Get();
            c->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, 1, 0);
            c->OMSetRenderTargets(0, nullptr, dsv);
            D3D11_VIEWPORT v{0, 0, float(shadowSize), float(shadowSize), 0, 1}; c->RSSetViewports(1, &v);
            fillCB(svp[k], eye, false);
            // Draw caster runs (instance index == position in sorted order).
            size_t j = 0;
            while (j < casters.size()) {
                size_t s = j; const GpuMesh* m = f.draws[size_t(order[size_t(casters[j])])].mesh;
                while (j < casters.size() && casters[j] == casters[s] + int(j - s) && f.draws[size_t(order[size_t(casters[j])])].mesh == m) j++;
                ID3D11Buffer* vbs[2] = {m->vb, instanceVB.Get()}; c->IASetVertexBuffers(0, 2, vbs, stride, off);
                c->IASetIndexBuffer(m->ib, DXGI_FORMAT_R32_UINT, 0);
                c->DrawIndexedInstanced(m->count, UINT(j - s), 0, 0, UINT(casters[s]));
                auto& ps = passStats[SP_Shadow0 + k]; ps.draws++; ps.tris += size_t(m->count / 3) * (j - s); ps.lampTris += size_t(m->lampCount / 3) * (j - s);
            }
        }
        c->RSSetState(rsSolid.Get());
        if (captureShadow) {
            c->OMSetRenderTargets(0, nullptr, nullptr);
            c->CopyResource(shadowFrozen.tex.Get(), shadow.tex.Get());
            frozenSvp[0] = svp[0]; frozenSvp[1] = svp[1]; hasFrozenShadow = true;
        }
    }
    stamp(1);

    // The sky is drawn after the opaque meshes (depth test against the cleared far plane: reversed-Z 0), so the sky
    // shader only runs where no mesh covers a sample.
    auto drawSky = [&]() {
        c->OMSetDepthStencilState(dsRead.Get(), 0); c->OMSetBlendState(bsOpaque.Get(), nullptr, 0xffffffff);
        c->IASetInputLayout(nullptr); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->VSSetShader(vsSky.Get(), nullptr, 0); c->PSSetShader(psSky.Get(), nullptr, 0); c->Draw(3, 0);
    };
    auto drawScene = [&](bool reflectPass, ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv, const std::vector<char>* vis) {
        c->OMSetBlendState(bsOpaque.Get(), nullptr, 0xffffffff);
        // Depth pre-pass: the expensive material shader then runs once per visible pixel.
        c->OMSetRenderTargets(0, nullptr, dsv); c->OMSetDepthStencilState(dsWrite.Get(), 0);
        drawMeshes(f, order, true, vis, &passStats[reflectPass ? SP_ReflDepth : SP_MainDepth]);
        c->OMSetRenderTargets(1, &rtv, dsv); c->OMSetDepthStencilState(dsRead.Get(), 0);
        ID3D11ShaderResourceView* shSrv = useFrozenShadow ? shadowFrozen.srv.Get() : shadow.srv.Get();
        ID3D11ShaderResourceView* rfSrv = reflectPass ? nullptr : (useFrozenRefl ? reflFrozen.srv.Get() : reflection.srv.Get());
        ID3D11ShaderResourceView* srv[3] = {nullptr, shSrv, rfSrv};
        c->PSSetShaderResources(0, 3, srv);
        drawMeshes(f, order, false, vis, &passStats[reflectPass ? SP_ReflColor : SP_MainColor]);
        c->PSSetShaderResources(0, 3, nullSRV);
    };
    auto drawFlakes = [&]() {
        c->OMSetDepthStencilState(dsRead.Get(), 0); c->OMSetBlendState(bsPremul.Get(), nullptr, 0xffffffff);
        if (f.snowfall > 0.01f) {
            c->IASetInputLayout(nullptr); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            c->VSSetShader(vsSnow.Get(), nullptr, 0); c->PSSetShader(psSnow.Get(), nullptr, 0);
            const float maxFlakes = quality == Quality::Low ? 2800.f : (quality == Quality::High ? 13000.f : 9000.f);
            c->DrawInstanced(4, UINT(maxFlakes * std::min(f.snowfall, 1.f)), 0, 0);
        }
        if (!f.particles.empty()) {
            std::vector<GpuParticle> ps(f.particles.size());
            // Back-to-front for soft alpha particles.
            std::vector<int> po(f.particles.size()); for (size_t i = 0; i < po.size(); i++) po[i] = int(i);
            std::sort(po.begin(), po.end(), [&](int a, int b) { return f.particles[size_t(a)].pos.z < f.particles[size_t(b)].pos.z; });
            for (size_t i = 0; i < po.size(); i++) {
                const auto& p = f.particles[size_t(po[i])]; auto& g = ps[i];
                put4(g.posSize, p.pos, p.size); put4(g.col, p.color, p.alpha); g.kind[0] = float(p.kind);
            }
            if (ps.size() > partCap) { partCap = ps.size() * 2; partVB = gpu->buffer(UINT(partCap * sizeof(GpuParticle)), D3D11_BIND_VERTEX_BUFFER, nullptr, true); }
            gpu->upload(partVB.Get(), ps.data(), ps.size() * sizeof(GpuParticle));
            UINT st = sizeof(GpuParticle), of = 0; c->IASetVertexBuffers(0, 1, partVB.GetAddressOf(), &st, &of);
            c->IASetInputLayout(partLayout.Get()); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            c->VSSetShader(vsPart.Get(), nullptr, 0); c->PSSetShader(psPart.Get(), nullptr, 0);
            c->DrawInstanced(4, UINT(ps.size()), 0, 0);
        }
    };

    // ---- planar reflection (ice / water, plus polished floors and wet streets on High)
    if (reflActive && !useFrozenRefl) {
        D3D11_RECT sc{0, 0, LONG(reflection.w), LONG(reflection.h)};
        {
            cullMask(vp, visMask);
            float u0 = 2, v0 = 2, u1 = -1, v1 = -1; bool all = false;
            for (size_t k = 0; k < order.size() && !all; k++) {
                const DrawItem& d = f.draws[size_t(order[k])];
                const bool wantsRefl = d.mesh->reflective || (quality == Quality::High && d.mesh->reflectiveHigh);
                if (!visMask[k] || !wantsRefl) continue;
                if (d.inst.boneOffset >= 0) { all = true; break; }
                for (int q = 0; q < 8; q++) {
                    V3 p = d.inst.world.point({q & 1 ? d.mesh->hi.x : d.mesh->lo.x, q & 2 ? d.mesh->hi.y : d.mesh->lo.y, q & 4 ? d.mesh->hi.z : d.mesh->lo.z});
                    float cx = vp.m[0][0] * p.x + vp.m[0][1] * p.y + vp.m[0][2] * p.z + vp.m[0][3];
                    float cy = vp.m[1][0] * p.x + vp.m[1][1] * p.y + vp.m[1][2] * p.z + vp.m[1][3];
                    float cw = vp.m[3][0] * p.x + vp.m[3][1] * p.y + vp.m[3][2] * p.z + vp.m[3][3];
                    if (cw < 1e-4f) { all = true; break; }   // reaches behind the eye
                    float u = cx / cw * .5f + .5f, v = .5f - cy / cw * .5f;
                    u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, v); v1 = std::max(v1, v);
                }
            }
            if (!all) {
                const float margin = .1f, rw = float(reflection.w), rh = float(reflection.h);
                if (u1 < u0) sc = {0, 0, 0, 0};
                else sc = {LONG(std::clamp(std::floor((u0 - margin) * rw), 0.f, rw)), LONG(std::clamp(std::floor((v0 - margin) * rh), 0.f, rh)),
                           LONG(std::clamp(std::ceil((u1 + margin) * rw), 0.f, rw)), LONG(std::clamp(std::ceil((v1 + margin) * rh), 0.f, rh))};
            }
        }
        M4 R; R.m[1][1] = -1; R.m[1][3] = 2 * f.waterLevel;
        V3 reye{eye.x, 2 * f.waterLevel - eye.y, eye.z};
        float clr[4] = {0, 0, 0, 0}; c->ClearRenderTargetView(reflection.rtv.Get(), clr);
        c->ClearDepthStencilView(reflDepth.dsv.Get(), D3D11_CLEAR_DEPTH, 0, 0);
        c->OMSetRenderTargets(1, reflection.rtv.GetAddressOf(), reflDepth.dsv.Get());
        D3D11_VIEWPORT v{0, 0, float(reflection.w), float(reflection.h), 0, 1}; c->RSSetViewports(1, &v);
        c->RSSetState(rsScissor.Get()); c->RSSetScissorRects(1, &sc);
        fillCB(vp * R, reye, true);
        cullMask(vp * R, visMask);
        drawScene(true, reflection.rtv.Get(), reflDepth.dsv.Get(), &visMask); drawSky();
        c->RSSetState(rsSolid.Get());
        if (quality == Quality::High) {
            c->OMSetRenderTargets(0, nullptr, nullptr);
            c->GenerateMips(reflection.srv.Get());
        }
        if (captureRefl) {
            c->OMSetRenderTargets(0, nullptr, nullptr);
            c->CopyResource(reflFrozen.tex.Get(), reflection.tex.Get());
            hasFrozenRefl = true;
        }
    } else if (captureRefl && !reflActive) {
        hasFrozenRefl = false;
    }
    stamp(2);

    // ---- main pass
    fillCB(vp, eye, false);
    cullMask(vp, visMask);
    ID3D11RenderTargetView* mainRtv = samples > 1 ? hdrMS.rtv.Get() : hdr.rtv.Get();
    float clr[4] = {0, 0, 0, 0}; c->ClearRenderTargetView(mainRtv, clr);
    c->ClearDepthStencilView(depthMS.dsv.Get(), D3D11_CLEAR_DEPTH, 0, 0);
    c->OMSetRenderTargets(1, &mainRtv, depthMS.dsv.Get());
    D3D11_VIEWPORT v{0, 0, float(W), float(H), 0, 1}; c->RSSetViewports(1, &v);
    drawScene(false, mainRtv, depthMS.dsv.Get(), &visMask); stamp(3); drawSky(); stamp(4); drawFlakes(); stamp(5);
    c->OMSetRenderTargets(0, nullptr, nullptr);
    if (samples > 1) c->ResolveSubresource(hdr.tex.Get(), 0, hdrMS.tex.Get(), 0, DXGI_FORMAT_R16G16B16A16_FLOAT);
    stamp(6);

    // ---- post
    PostCB pc{};
    auto postSet = [&](const Target& src) {
        pc.texel[0] = 1.f / src.w; pc.texel[1] = 1.f / src.h; pc.texel[2] = float(src.w); pc.texel[3] = float(src.h);
        gpu->upload(postCB.Get(), &pc, sizeof pc);
    };
    const auto& P = f.post;
    const bool runDof = P.dofAmount > 0 && quality != Quality::Low;
    pc.grade0[0] = P.exposure; pc.grade0[1] = P.bloom; pc.grade0[2] = P.vignette; pc.grade0[3] = P.grain;
    pc.grade1[0] = P.saturation; pc.grade1[1] = P.contrast; pc.grade1[2] = float(int(f.style)); pc.grade1[3] = wrapShaderTime(f.time);
    put4(pc.lift, P.lift, P.focusDist); put4(pc.gain, P.gain, P.focusRange);
    pc.dof[0] = runDof ? P.dofAmount * (W / 1280.f) : 0.f; pc.dof[1] = P.tiltShift; pc.dof[2] = P.weave; pc.dof[3] = 0;
    pc.frame[0] = float(frameIndex % 65536u); pc.frame[2] = float(int(quality));
    c->VSSetConstantBuffers(0, 1, postCB.GetAddressOf()); c->PSSetConstantBuffers(0, 1, postCB.GetAddressOf());
    c->PSSetSamplers(1, 1, linSampler.GetAddressOf());

    const int bloomLevels = quality == Quality::Low ? 3 : 6;
    postSet(hdr); { ID3D11ShaderResourceView* s[1] = {hdr.srv.Get()}; fullscreen(psPrefilter.Get(), bloom[0], s, 1); }
    for (int k = 1; k < bloomLevels; k++) { postSet(bloom[k - 1]); ID3D11ShaderResourceView* s[1] = {bloom[k - 1].srv.Get()}; fullscreen(psDown.Get(), bloom[k], s, 1); }
    for (int k = bloomLevels - 1; k > 0; k--) { postSet(bloom[k]); ID3D11ShaderResourceView* s[1] = {bloom[k].srv.Get()}; fullscreen(psUp.Get(), bloom[k - 1], s, 1, true); }
    stamp(7);
    if (runDof) { postSet(hdr); ID3D11ShaderResourceView* s[1] = {hdr.srv.Get()}; fullscreen(psDof.Get(), dofT, s, 1); }
    stamp(8);
    postSet(hdr);
    { ID3D11ShaderResourceView* s[3] = {hdr.srv.Get(), bloom[0].srv.Get(), dofT.srv.Get()}; fullscreen(psComposite.Get(), ldr[slot], s, 3); }
    stamp(9);
    if (profiling) {
        c->End(qDisjoint.Get());
        timingsPending = true;
    }
}

void Renderer::readTimings() {
    if (!timingsPending) return;
    timingsPending = false;
    auto* c = gpu->ctx.Get();
    {
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
        while (c->GetData(qDisjoint.Get(), &dj, sizeof dj, 0) != S_OK) Sleep(0);
        UINT64 ts[10]{};
        for (int i = 0; i < 10; i++) while (c->GetData(qStamp[i].Get(), &ts[i], sizeof(UINT64), 0) != S_OK) Sleep(0);
        static const char* names[] = {"shadows", "reflection", "meshes", "sky", "snow+particles", "resolve", "bloom", "dof", "composite"};
        timings.clear();
        if (!dj.Disjoint) for (int i = 1; i < 10; i++) timings.push_back({names[i - 1], double(ts[i] - ts[i - 1]) * 1e3 / double(dj.Frequency)});
    }
}

void Renderer::renderWipe(const FrameDesc& f, uint32_t frameIndex) {
    auto* c = gpu->ctx.Get();
    if (f.draws.empty()) {
        float zero[4] = {0, 0, 0, 0};
        c->ClearRenderTargetView(wipeTex.rtv.Get(), zero);
        return;
    }
    std::vector<int> order(f.draws.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const DrawItem &x = f.draws[size_t(a)], &y = f.draws[size_t(b)];
        bool dx = x.inst.alpha < .999f, dy = y.inst.alpha < .999f;
        return dx != dy ? dy : x.mesh < y.mesh;
    });
    ensureInstances(order.size() + 1);
    {
        std::vector<GpuInstance> inst(order.size());
        for (size_t k = 0; k < order.size(); k++) {
            const auto& d = f.draws[size_t(order[k])].inst; auto& g = inst[k];
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) g.r[r][q] = d.world.m[r][q];
            g.tint[0] = d.tint.x; g.tint[1] = d.tint.y; g.tint[2] = d.tint.z; g.tint[3] = d.alpha;
            g.mat[0] = float(d.material); g.mat[1] = float(d.boneOffset); g.mat[2] = d.emissive; g.mat[3] = d.variation;
        }
        gpu->upload(instanceVB.Get(), inst.data(), inst.size() * sizeof(GpuInstance));
    }
    ensureBones(f.bones.size() + 1);
    if (!f.bones.empty()) {
        std::vector<float> rows(f.bones.size() * 12);
        for (size_t b = 0; b < f.bones.size(); b++) for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) rows[b * 12 + r * 4 + q] = f.bones[b].m[r][q];
        gpu->upload(boneBuf.Get(), rows.data(), rows.size() * 4);
    }

    const float nearZ = 0.08f;
    M4 view = lensView(f.lens), proj = lensProjection(f.lens, nearZ), vp = proj * view;
    V3 eye = f.lens.pos + V3{0, f.lens.eye, 0};
    V3 L = normalize(f.sunDir);
    auto lightVP = [&](V3 focus, float R) {
        M4 lv = M4::lookAt(focus + L * (R * 3), focus, std::fabs(L.y) > .95f ? V3{0, 0, 1} : V3{0, 1, 0});
        return M4::ortho(-R, R, -R, R, 0.1f, R * 6) * lv;
    };
    M4 svp0 = lightVP(f.shadowFocus, f.shadowRadius);

    SceneCB cb{};
    auto fillCB = [&](const M4& viewProj, V3 cam, bool shadowsOn) {
        put(cb.viewProj, viewProj); put(cb.invViewProj, inverse4(viewProj)); put(cb.shadowVP[0], svp0); put(cb.shadowVP[1], svp0);
        put4(cb.camPos, cam, float(f.time)); put4(cb.sunDir, L, float(int(f.style)));
        put4(cb.sunColor, f.sunColor, f.flicker); put4(cb.skyAmb, f.skyAmbient, f.stepTime); put4(cb.groundAmb, f.groundAmbient, 0);
        put4(cb.rimColor, f.rimColor, 0); put4(cb.fogColor, f.fog.color, 0); // no distance fog on close-up wipe actor
        cb.fogParams[0] = 0; cb.fogParams[1] = 1000; cb.fogParams[2] = 0; cb.fogParams[3] = 0;
        cb.screen[0] = float(W); cb.screen[1] = float(H); cb.screen[2] = 1.f / W; cb.screen[3] = 1.f / H;
        cb.lensP[0] = f.lens.focal; cb.lensP[1] = f.lens.horizon; cb.lensP[2] = f.lens.eye; cb.lensP[3] = 0;
        size_t nl = std::min<size_t>(f.lights.size(), size_t(kMaxLights));
        for (size_t i = 0; i < nl; i++) { put4(cb.lightPos[i], f.lights[i].pos, f.lights[i].radius); put4(cb.lightCol[i], f.lights[i].color, f.lights[i].flicker); }
        cb.counts[0] = float(nl); cb.counts[1] = 1.f; // WIPE_PASS: PS_Mesh writes alpha = 1.0
        cb.counts[2] = shadowsOn ? 1.f : 0.f; cb.counts[3] = textures && matTex.loaded > 0 ? 1.f : 0.f;
        cb.skyMisc[3] = float(int(quality));
        cb.backdropC[3] = 1.f / float(shadowSize);
        gpu->upload(sceneCB.Get(), &cb, sizeof cb);
    };

    ID3D11ShaderResourceView* nullSRV[3] = {};
    c->VSSetConstantBuffers(0, 1, sceneCB.GetAddressOf()); c->PSSetConstantBuffers(0, 1, sceneCB.GetAddressOf());
    c->VSSetShaderResources(0, 1, boneSRV.GetAddressOf());
    ID3D11SamplerState* samps[3] = {cmpSampler.Get(), linSampler.Get(), wrapSampler.Get()};
    c->PSSetSamplers(0, 3, samps);
    c->PSSetShaderResources(0, 3, nullSRV);
    ID3D11ShaderResourceView* texSRV[3] = {matTex.albedo.Get(), matTex.surface.Get(), nullptr};
    c->PSSetShaderResources(3, 3, texSRV);

    // Single tight shadow cascade for crisp self-shadowing on the close-up actor.
    c->RSSetState(rsShadow.Get()); c->OMSetDepthStencilState(dsShadow.Get(), 0); c->OMSetBlendState(bsOpaque.Get(), nullptr, 0xffffffff);
    c->ClearDepthStencilView(shadowDsv[0].Get(), D3D11_CLEAR_DEPTH, 1, 0);
    c->OMSetRenderTargets(0, nullptr, shadowDsv[0].Get());
    D3D11_VIEWPORT svp{0, 0, float(shadowSize), float(shadowSize), 0, 1}; c->RSSetViewports(1, &svp);
    fillCB(svp0, eye, false);
    c->IASetInputLayout(meshLayout.Get()); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(vsShadow.Get(), nullptr, 0); c->PSSetShader(nullptr, nullptr, 0);
    UINT stride[2] = {sizeof(Vertex), sizeof(GpuInstance)}, off[2] = {0, 0};
    for (size_t k = 0; k < order.size(); ) {
        size_t s0 = k; const GpuMesh* m = f.draws[size_t(order[k])].mesh;
        while (k < order.size() && f.draws[size_t(order[k])].mesh == m) k++;
        ID3D11Buffer* vbs[2] = {m->vb, instanceVB.Get()};
        c->IASetVertexBuffers(0, 2, vbs, stride, off);
        c->IASetIndexBuffer(m->ib, DXGI_FORMAT_R32_UINT, 0);
        c->DrawIndexedInstanced(m->count, UINT(k - s0), 0, 0, UINT(s0));
    }
    c->RSSetState(rsSolid.Get());

    // Main actor pass into transparent HDR target (alpha = 0 background, alpha = 1 actor).
    fillCB(vp, eye, true);
    ID3D11RenderTargetView* wipeRtv = samples > 1 ? hdrMS.rtv.Get() : hdr.rtv.Get();
    float clr[4] = {0, 0, 0, 0};
    c->ClearRenderTargetView(wipeRtv, clr);
    c->ClearDepthStencilView(depthMS.dsv.Get(), D3D11_CLEAR_DEPTH, 0, 0);
    D3D11_VIEWPORT vpMain{0, 0, float(W), float(H), 0, 1}; c->RSSetViewports(1, &vpMain);
    c->OMSetBlendState(bsOpaque.Get(), nullptr, 0xffffffff);
    c->OMSetRenderTargets(0, nullptr, depthMS.dsv.Get()); c->OMSetDepthStencilState(dsWrite.Get(), 0);
    drawMeshes(f, order, true);
    c->OMSetRenderTargets(1, &wipeRtv, depthMS.dsv.Get()); c->OMSetDepthStencilState(dsRead.Get(), 0);
    ID3D11ShaderResourceView* srv[3] = {nullptr, shadow.srv.Get(), nullptr};
    c->PSSetShaderResources(0, 3, srv);
    drawMeshes(f, order, false, nullptr, nullptr, false);
    c->PSSetShaderResources(0, 3, nullSRV);
    c->OMSetRenderTargets(0, nullptr, nullptr);
    if (samples > 1) c->ResolveSubresource(hdr.tex.Get(), 0, hdrMS.tex.Get(), 0, DXGI_FORMAT_R16G16B16A16_FLOAT);

    // Composite into wipeTex (premultiplied sRGB + MSAA alpha, frame.y = 1.0).
    PostCB pc{};
    pc.texel[0] = 1.f / W; pc.texel[1] = 1.f / H; pc.texel[2] = float(W); pc.texel[3] = float(H);
    const auto& P = f.post;
    pc.grade0[0] = P.exposure; pc.grade0[1] = 0; pc.grade0[2] = 0; pc.grade0[3] = P.grain;
    pc.grade1[0] = P.saturation; pc.grade1[1] = P.contrast; pc.grade1[2] = float(int(f.style)); pc.grade1[3] = wrapShaderTime(f.time);
    put4(pc.lift, P.lift, P.focusDist); put4(pc.gain, P.gain, P.focusRange);
    pc.frame[0] = float(frameIndex % 65536u); pc.frame[1] = 1.f; // wipe composite mode
    gpu->upload(postCB.Get(), &pc, sizeof pc);
    c->VSSetConstantBuffers(0, 1, postCB.GetAddressOf()); c->PSSetConstantBuffers(0, 1, postCB.GetAddressOf());
    c->PSSetSamplers(1, 1, linSampler.GetAddressOf());
    ID3D11ShaderResourceView* csrv[3] = {hdr.srv.Get(), nullptr, nullptr};
    fullscreen(psComposite.Get(), wipeTex, csrv, 3);
}

void Renderer::present(ID3D11RenderTargetView* rtv, int vx, int vy, int vw, int vh, const TransitionParams& tr) {
    auto* c = gpu->ctx.Get();
    PostCB pc{};
    pc.texel[0] = 1.f / W; pc.texel[1] = 1.f / H; pc.texel[2] = float(W); pc.texel[3] = float(H);
    pc.grade0[0] = float(std::max(vw, 1));
    pc.grade0[1] = float(std::max(vh, 1));
    const bool upscaling = (W < vw || H < vh);
    if (quality == Quality::Low && upscaling) {
        pc.grade0[2] = 1.f; // FSR-style EASU + RCAS spatial upscaling
        pc.grade0[3] = 0.52f;
    } else if (quality == Quality::High) {
        pc.grade0[2] = upscaling ? 1.f : 2.f; // Native RCAS optical crispness
        pc.grade0[3] = 0.18f;
    }
    pc.grade1[2] = float(int(tr.style));
    pc.grade1[3] = wrapShaderTime(tr.time);
    pc.dof[3] = tr.progress;
    pc.frame[0] = tr.progress;
    pc.frame[1] = float(tr.id);
    pc.frame[2] = tr.seed;
    pc.frame[3] = float(W) / std::max(float(H), 1.f);
    for (int k = 0; k < 4; ++k) pc.transitionExtra[k] = tr.extra[k];
    gpu->upload(postCB.Get(), &pc, sizeof pc);
    c->PSSetConstantBuffers(0, 1, postCB.GetAddressOf()); c->PSSetSamplers(1, 1, linSampler.GetAddressOf());
    c->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT vp{float(vx), float(vy), float(vw), float(vh), 0, 1}; c->RSSetViewports(1, &vp);
    c->OMSetBlendState(bsOpaque.Get(), nullptr, 0xffffffff); c->OMSetDepthStencilState(dsOff.Get(), 0);
    c->IASetInputLayout(nullptr); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(vsFull.Get(), nullptr, 0); c->PSSetShader(psBlend.Get(), nullptr, 0);
    ID3D11ShaderResourceView* s[3] = {ldr[0].srv.Get(), ldr[1].srv.Get(), tr.hasWipe ? wipeTex.srv.Get() : nullptr};
    c->PSSetShaderResources(0, 3, s);
    c->Draw(3, 0);
    ID3D11ShaderResourceView* none[3] = {}; c->PSSetShaderResources(0, 3, none);
}

void Renderer::readbackTransition(const TransitionParams& tr, std::vector<uint8_t>& rgba) {
    present(blendOut.rtv.Get(), 0, 0, W, H, tr);
    D3D11_TEXTURE2D_DESC d{}; blendOut.tex->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> st; check(gpu->dev->CreateTexture2D(&d, nullptr, &st), "staging");
    gpu->ctx->CopyResource(st.Get(), blendOut.tex.Get());
    D3D11_MAPPED_SUBRESOURCE m{}; check(gpu->ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m), "map staging");
    rgba.resize(size_t(W) * H * 4);
    for (int y = 0; y < H; y++) memcpy(&rgba[size_t(y) * W * 4], (uint8_t*)m.pData + size_t(y) * m.RowPitch, size_t(W) * 4);
    gpu->ctx->Unmap(st.Get(), 0);
}

void Renderer::readback(int slot, std::vector<uint8_t>& rgba) {
    D3D11_TEXTURE2D_DESC d{}; ldr[slot].tex->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> st; check(gpu->dev->CreateTexture2D(&d, nullptr, &st), "staging");
    gpu->ctx->CopyResource(st.Get(), ldr[slot].tex.Get());
    D3D11_MAPPED_SUBRESOURCE m{}; check(gpu->ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m), "map staging");
    rgba.resize(size_t(W) * H * 4);
    for (int y = 0; y < H; y++) memcpy(&rgba[size_t(y) * W * 4], (uint8_t*)m.pData + size_t(y) * m.RowPitch, size_t(W) * 4);
    gpu->ctx->Unmap(st.Get(), 0);
}

} // namespace wp
