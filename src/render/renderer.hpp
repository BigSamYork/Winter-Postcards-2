#pragma once
// Executes a FrameDesc: shadow cascades, optional planar reflection, sky,
// meshes, snowfall, particles, then post-processing into an LDR postcard.
#include "gpu.hpp"
#include "frame.hpp"
#include "textures.hpp"
#include "backdrop.hpp"

namespace wp {

// Controls whether Renderer::render() captures or reuses a frozen shadow map + planar reflection
// for an outgoing postcard late in a fade (t > 0.6), skipping those two passes while keeping the card live.
enum class RenderReuse { None, Capture, Frozen };

class Renderer {
public:
    void init(Gpu& gpu, int width, int height, int msaa = 4);
    void resize(int width, int height);
    // Renders a postcard into the given LDR slot (0 or 1).
    void render(const FrameDesc& f, int slot, uint32_t frameIndex, RenderReuse reuse = RenderReuse::None);
    // Renders a foreground wipe actor into wipeTex (premultiplied RGBA, transparent background).
    void renderWipe(const FrameDesc& f, uint32_t frameIndex);
#ifdef _WIN32
    // Draws slot 0 (transitioning toward slot 1 via tr) into a target viewport.
    void present(ID3D11RenderTargetView* rtv, int vx, int vy, int vw, int vh, const TransitionParams& tr);
    // Convenience overload: plain dissolve (used by tools or legacy callers).
    void present(ID3D11RenderTargetView* rtv, int vx, int vy, int vw, int vh, float t) {
        TransitionParams tr; tr.id = -1; tr.progress = t; present(rtv, vx, vy, vw, vh, tr);
    }
    // Runs PS_Blend into the offscreen blendOut target (for benchmarking without CPU readback).
    void presentOffscreen(const TransitionParams& tr) { present(blendOut.rtv.Get(), 0, 0, W, H, tr); }
#else
    // Draws slot 0 (transitioning toward slot 1 via tr) into a Metal drawable texture (id<MTLTexture>) and commits.
    void present(GpuTextureHandle dstTex, void* drawable, int vx, int vy, int vw, int vh, const TransitionParams& tr);
    void presentOffscreen(const TransitionParams& tr);
#endif
    // Runs PS_Blend into an offscreen target and reads it back as RGBA8 (for wp-tool contact sheets).
    void readbackTransition(const TransitionParams& tr, std::vector<uint8_t>& rgba);
    // Reads back an LDR slot as RGBA8.
    void readback(int slot, std::vector<uint8_t>& rgba);
    int width() const { return W; }
    int height() const { return H; }
    Gpu* gpu = nullptr;
    // GPU pass timings (ms) of the last render() when profiling is on: render() only records the timestamps; call
    // readTimings() after the GPU has finished (for tools; it waits for the queries).
    bool profiling = false;
    std::vector<std::pair<const char*, double>> timings;
    void readTimings();
    // Draw calls and triangles submitted per pass by the last render(), after culling (D3D11; for wp-tool bench).
    enum StatPass { SP_Shadow0, SP_Shadow1, SP_ReflDepth, SP_ReflColor, SP_MainDepth, SP_MainColor, SP_Count };
    struct PassStat { size_t draws = 0, tris = 0, lampTris = 0; };
    PassStat passStats[SP_Count];
    static const char* statName(int i) {
        static const char* n[SP_Count] = {"shadow near", "shadow far", "refl depth", "refl colour", "main depth", "main colour"};
        return i >= 0 && i < SP_Count ? n[i] : "?";
    }
    // Material textures (on unless WP_NO_TEXTURES is set: the procedural-only look, for A/B comparisons).
    bool textures = true;

private:
    int W = 0, H = 0, samples = 4;
#ifdef _WIN32
    ComPtr<ID3D11Query> qDisjoint, qStamp[12];
    bool timingsPending = false;
    void stamp(int i);
    Target hdrMS, depthMS, hdr, reflection, reflDepth, shadow, shadowFrozen, reflFrozen, ldr[2], blendOut, wipeTex, dofT, bloom[6];
    M4 frozenSvp[2];
    bool hasFrozenShadow = false, hasFrozenRefl = false;
    // Static-caster depth of the far shadow cascade for the last two sets drawn (see render()).
    struct FarShadow { ComPtr<ID3D11Texture2D> tex; const void* key = nullptr; M4 svp; uint64_t lastUse = 0; };
    FarShadow farShadow[2];
    uint64_t farShadowClock = 0;
    ComPtr<ID3D11VertexShader> vsMesh, vsShadow, vsSky, vsSnow, vsPart, vsFull;
    ComPtr<ID3D11PixelShader> psMesh, psDepthClip, psSky, psSnow, psPart, psPrefilter, psDown, psUp, psDof, psComposite, psBlend;
    ComPtr<ID3D11DepthStencilView> shadowDsv[2];
    ComPtr<ID3D11InputLayout> meshLayout, partLayout;
    ComPtr<ID3D11Buffer> sceneCB, postCB, instanceVB, partVB, boneBuf;
    ComPtr<ID3D11ShaderResourceView> boneSRV;
    ComPtr<ID3D11SamplerState> cmpSampler, linSampler, wrapSampler;
    MaterialTextures matTex;
    ComPtr<ID3D11RasterizerState> rsSolid, rsShadow;
    ComPtr<ID3D11DepthStencilState> dsWrite, dsRead, dsOff, dsShadow;
    ComPtr<ID3D11BlendState> bsOpaque, bsPremul, bsAdd;
    size_t instanceCap = 0, partCap = 0, boneCap = 0;

    void createTargets();
    void ensureInstances(size_t n);
    void ensureBones(size_t n);
    void drawMeshes(const FrameDesc& f, const std::vector<int>& order, bool depthOnly, const std::vector<char>* vis = nullptr, PassStat* stat = nullptr);
    void fullscreen(ID3D11PixelShader* ps, Target& dst, ID3D11ShaderResourceView* const* srvs, int nsrv, bool additive = false);
#else
    struct Impl;
    Impl* impl = nullptr;
    MaterialTextures matTex;
    void createTargets();
#endif
};

// Upstream-compatible projection (1280x600 lens, level camera, reversed-Z).
M4 lensProjection(const Lens& l, float nearZ);
M4 lensView(const Lens& l);

} // namespace wp
