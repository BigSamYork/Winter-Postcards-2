// macOS Metal implementation of wp::Renderer — mirrors src/render/renderer.cpp pass-for-pass:
// 2048^2 2-slice shadow cascades, optional half-res planar reflection (with frozen reuse),
// 4x MSAA reversed-Z HDR pass (sky, depth pre-pass, meshes, snow, particles), 6-level bloom,
// tilt-shift DoF, ACES composite, foreground actor wipe, and all 17 transitions (PS_Blend).
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include "../render/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace wp {

namespace {

// Must match shaders/scene.hlsl cbuffer Scene and shaders/post.hlsl cbuffer Post byte-for-byte.
struct alignas(16) SceneCB {
    float viewProj[16], invViewProj[16], shadowVP[2][16];
    float camPos[4], sunDir[4], sunColor[4], skyAmb[4], groundAmb[4], rimColor[4], fogColor[4], fogParams[4], screen[4], lensP[4];
    float lightPos[kMaxLights][4], lightCol[kMaxLights][4];
    float counts[4];
    float skyZenith[4], skyHorizon[4], skyHaze[4], skySunDir[4], skySunCol[4], skyMoonDir[4], skyAurora[4], skyMisc[4];
    float skyMeteorA[4], skyMeteorB[4];
    float backdropA[4], backdropB[4], backdropC[4];
};
struct alignas(16) PostCB {
    float texel[4], grade0[4], grade1[4], lift[4], gain[4], dof[4], frame[4], transitionExtra[4];
};
static_assert(sizeof(SceneCB) % 16 == 0, "SceneCB alignment");
static_assert(sizeof(SceneCB) <= 4096, "SceneCB must fit in Metal setBytes");
static_assert(sizeof(PostCB) == 8 * 16, "PostCB size");

struct GpuInstance { float r[3][4]; float tint[4]; float mat[4]; };
struct GpuParticle { float posSize[4]; float col[4]; float kind[4]; };

float wrapShaderTime(double t) { double w = std::fmod(t, 3600.0); return float(w < 0 ? w + 3600.0 : w); }
void put(float* d, const M4& m) { M4 t = m.transposed(); memcpy(d, t.m, 64); }
void put4(float* d, V3 v, float w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; }

M4 inverse4(const M4& a) {
    const float* m = &a.m[0][0]; float inv[16];
    inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    M4 r; float* o = &r.m[0][0]; for (int i = 0; i < 16; i++) o[i] = inv[i] / det; return r;
}

id<MTLTexture> makeColorTex(id<MTLDevice> dev, int w, int h, MTLPixelFormat fmt, int samples) {
    MTLTextureDescriptor* d = [[MTLTextureDescriptor alloc] init];
    d.textureType = samples > 1 ? MTLTextureType2DMultisample : MTLTextureType2D;
    d.pixelFormat = fmt;
    d.width = NSUInteger(std::max(w, 1));
    d.height = NSUInteger(std::max(h, 1));
    d.sampleCount = NSUInteger(samples);
    d.usage = samples > 1 ? MTLTextureUsageRenderTarget : (MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
    d.storageMode = MTLStorageModePrivate;
    return [dev newTextureWithDescriptor:d];
}

id<MTLTexture> makeDepthTex(id<MTLDevice> dev, int w, int h, int samples, int slices = 1, bool readable = false) {
    MTLTextureDescriptor* d = [[MTLTextureDescriptor alloc] init];
    if (slices > 1) { d.textureType = MTLTextureType2DArray; d.arrayLength = NSUInteger(slices); }
    else d.textureType = samples > 1 ? MTLTextureType2DMultisample : MTLTextureType2D;
    d.pixelFormat = MTLPixelFormatDepth32Float;
    d.width = NSUInteger(std::max(w, 1));
    d.height = NSUInteger(std::max(h, 1));
    d.sampleCount = NSUInteger(samples);
    d.usage = readable ? (MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead) : MTLTextureUsageRenderTarget;
    d.storageMode = MTLStorageModePrivate;
    return [dev newTextureWithDescriptor:d];
}

MTLVertexDescriptor* meshVertexDesc() {
    MTLVertexDescriptor* vd = [[MTLVertexDescriptor alloc] init];
    // Per-vertex stream at buffer(28)
    vd.attributes[0].format = MTLVertexFormatFloat3;           vd.attributes[0].offset = 0;  vd.attributes[0].bufferIndex = 28;
    vd.attributes[1].format = MTLVertexFormatFloat3;           vd.attributes[1].offset = 12; vd.attributes[1].bufferIndex = 28;
    vd.attributes[2].format = MTLVertexFormatUChar4Normalized; vd.attributes[2].offset = 24; vd.attributes[2].bufferIndex = 28;
    vd.attributes[3].format = MTLVertexFormatUChar4;           vd.attributes[3].offset = 28; vd.attributes[3].bufferIndex = 28;
    vd.attributes[4].format = MTLVertexFormatUChar4Normalized; vd.attributes[4].offset = 32; vd.attributes[4].bufferIndex = 28;
    vd.layouts[28].stride = sizeof(Vertex);
    vd.layouts[28].stepFunction = MTLVertexStepFunctionPerVertex;
    // Per-instance stream at buffer(29)
    vd.attributes[5].format = MTLVertexFormatFloat4; vd.attributes[5].offset = 0;  vd.attributes[5].bufferIndex = 29;
    vd.attributes[6].format = MTLVertexFormatFloat4; vd.attributes[6].offset = 16; vd.attributes[6].bufferIndex = 29;
    vd.attributes[7].format = MTLVertexFormatFloat4; vd.attributes[7].offset = 32; vd.attributes[7].bufferIndex = 29;
    vd.attributes[8].format = MTLVertexFormatFloat4; vd.attributes[8].offset = 48; vd.attributes[8].bufferIndex = 29;
    vd.attributes[9].format = MTLVertexFormatFloat4; vd.attributes[9].offset = 64; vd.attributes[9].bufferIndex = 29;
    vd.layouts[29].stride = sizeof(GpuInstance);
    vd.layouts[29].stepFunction = MTLVertexStepFunctionPerInstance;
    return vd;
}

MTLVertexDescriptor* partVertexDesc() {
    MTLVertexDescriptor* vd = [[MTLVertexDescriptor alloc] init];
    vd.attributes[0].format = MTLVertexFormatFloat4; vd.attributes[0].offset = 0;  vd.attributes[0].bufferIndex = 29;
    vd.attributes[1].format = MTLVertexFormatFloat4; vd.attributes[1].offset = 16; vd.attributes[1].bufferIndex = 29;
    vd.attributes[2].format = MTLVertexFormatFloat4; vd.attributes[2].offset = 32; vd.attributes[2].bufferIndex = 29;
    vd.layouts[29].stride = sizeof(GpuParticle);
    vd.layouts[29].stepFunction = MTLVertexStepFunctionPerInstance;
    return vd;
}

id<MTLRenderPipelineState> makePSO(id<MTLDevice> dev, id<MTLLibrary> lib, const char* vsName, const char* psName,
                                   MTLVertexDescriptor* vd, MTLPixelFormat colorFmt, MTLPixelFormat depthFmt,
                                   int samples, int blendMode /*0 opaque, 1 premul, 2 add, 3 noColorWrite*/) {
    id<MTLFunction> vf = [lib newFunctionWithName:[NSString stringWithUTF8String:vsName]];
    if (!vf) throw std::runtime_error(std::string("Missing Metal vertex function: ") + vsName);
    id<MTLFunction> pf = nil;
    if (psName) {
        pf = [lib newFunctionWithName:[NSString stringWithUTF8String:psName]];
        if (!pf) throw std::runtime_error(std::string("Missing Metal fragment function: ") + psName);
    }
    MTLRenderPipelineDescriptor* pd = [[MTLRenderPipelineDescriptor alloc] init];
    pd.vertexFunction = vf;
    pd.fragmentFunction = pf;
    pd.vertexDescriptor = vd;
    pd.rasterSampleCount = NSUInteger(samples);
    if (colorFmt != MTLPixelFormatInvalid) {
        pd.colorAttachments[0].pixelFormat = colorFmt;
        if (blendMode == 3) {
            pd.colorAttachments[0].writeMask = MTLColorWriteMaskNone;
        } else if (blendMode == 1) {
            pd.colorAttachments[0].blendingEnabled = YES;
            pd.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
            pd.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            pd.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
            pd.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorZero;
            pd.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOne;
            pd.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
            pd.colorAttachments[0].writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        } else if (blendMode == 2) {
            pd.colorAttachments[0].blendingEnabled = YES;
            pd.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
            pd.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOne;
            pd.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
            pd.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorZero;
            pd.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOne;
            pd.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
            pd.colorAttachments[0].writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        }
    }
    pd.depthAttachmentPixelFormat = depthFmt;
    NSError* err = nil;
    id<MTLRenderPipelineState> pso = [dev newRenderPipelineStateWithDescriptor:pd error:&err];
    if (!pso) {
        std::string msg = std::string("Failed to create Metal PSO (") + vsName + "/" + (psName ? psName : "nil") + ")";
        if (err) msg += ": " + std::string([[err localizedDescription] UTF8String]);
        throw std::runtime_error(msg);
    }
    return pso;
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

struct Renderer::Impl {
    id<MTLDevice> dev = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLLibrary> lib = nil;

    // Pipelines
    id<MTLRenderPipelineState> psoShadow = nil;
    id<MTLRenderPipelineState> psoDepthPreMS = nil, psoDepthPre1 = nil;
    id<MTLRenderPipelineState> psoDepthClipMS = nil, psoDepthClip1 = nil;
    id<MTLRenderPipelineState> psoSkyMS = nil, psoSky1 = nil;
    id<MTLRenderPipelineState> psoMeshMS = nil, psoMesh1 = nil;
    id<MTLRenderPipelineState> psoSnowMS = nil, psoPartMS = nil;
    id<MTLRenderPipelineState> psoPrefilter = nil, psoDown = nil, psoUp = nil, psoDof = nil;
    id<MTLRenderPipelineState> psoComposite = nil, psoBlendRGBA = nil, psoBlendBGRA = nil;

    // Depth-stencil states & samplers
    id<MTLDepthStencilState> dsWrite = nil, dsRead = nil, dsOff = nil, dsShadow = nil;
    id<MTLSamplerState> cmpSampler = nil, linSampler = nil, wrapSampler = nil;

    // Render targets
    id<MTLTexture> hdrMS = nil, depthMS = nil, hdr = nil;
    id<MTLTexture> reflection = nil, reflFrozen = nil, reflDepth = nil;
    id<MTLTexture> shadow = nil, shadowFrozen = nil;
    id<MTLTexture> ldr[2] = {nil, nil}, blendOut = nil, wipeTex = nil, dofT = nil, bloom[6] = {};
    id<MTLTexture> dummy2D = nil, dummy2DArray = nil;

    // Dynamic buffers (per-frame allocated or grown safely; synchronized via waitUntilCompleted on offscreen or triple-buffered)
    id<MTLBuffer> instBuf = nil, partBuf = nil, boneBuf = nil;
    size_t instCap = 0, partCap = 0, boneCap = 0;
    M4 frozenSvp[2];
    bool hasFrozenShadow = false, hasFrozenRefl = false;

    void ensureInst(size_t n) {
        if (n <= instCap && instBuf) return;
        instCap = std::max<size_t>(n * 3 / 2, 1024);
        instBuf = [dev newBufferWithLength:instCap * sizeof(GpuInstance) options:MTLResourceStorageModeShared];
    }
    void ensurePart(size_t n) {
        if (n <= partCap && partBuf) return;
        partCap = std::max<size_t>(n * 2, 256);
        partBuf = [dev newBufferWithLength:partCap * sizeof(GpuParticle) options:MTLResourceStorageModeShared];
    }
    void ensureBones(size_t n) {
        if (n <= boneCap && boneBuf) return;
        boneCap = std::max<size_t>(n * 3 / 2, 4096);
        boneBuf = [dev newBufferWithLength:boneCap * 48 options:MTLResourceStorageModeShared];
    }
};

void Renderer::init(Gpu& g, int width, int height, int msaa) {
    @autoreleasepool {
        gpu = &g;
        impl = new Impl();
        impl->dev = (__bridge id<MTLDevice>)g.device;
        impl->queue = (__bridge id<MTLCommandQueue>)g.queue;
        impl->lib = (__bridge id<MTLLibrary>)g.library;
        // Clamp MSAA to device support (4x supported on all modern macOS GPUs).
        samples = [impl->dev supportsTextureSampleCount:NSUInteger(msaa)] ? msaa : 1;

        MTLVertexDescriptor* mvd = meshVertexDesc();
        MTLVertexDescriptor* pvd = partVertexDesc();
        impl->psoShadow     = makePSO(impl->dev, impl->lib, "VS_Shadow", nullptr,       mvd, MTLPixelFormatInvalid,     MTLPixelFormatDepth32Float, 1,       0);
        impl->psoDepthPreMS = makePSO(impl->dev, impl->lib, "VS_Mesh",   nullptr,       mvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, samples, 3);
        impl->psoDepthPre1  = makePSO(impl->dev, impl->lib, "VS_Mesh",   nullptr,       mvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, 1,       3);
        impl->psoDepthClipMS= makePSO(impl->dev, impl->lib, "VS_Mesh",   "PS_DepthClip",mvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, samples, 3);
        impl->psoDepthClip1 = makePSO(impl->dev, impl->lib, "VS_Mesh",   "PS_DepthClip",mvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, 1,       3);
        impl->psoSkyMS      = makePSO(impl->dev, impl->lib, "VS_Sky",    "PS_Sky",      nil, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, samples, 0);
        impl->psoSky1       = makePSO(impl->dev, impl->lib, "VS_Sky",    "PS_Sky",      nil, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, 1,       0);
        impl->psoMeshMS     = makePSO(impl->dev, impl->lib, "VS_Mesh",   "PS_Mesh",     mvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, samples, 0);
        impl->psoMesh1      = makePSO(impl->dev, impl->lib, "VS_Mesh",   "PS_Mesh",     mvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, 1,       0);
        impl->psoSnowMS     = makePSO(impl->dev, impl->lib, "VS_Snow",   "PS_Snow",     nil, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, samples, 1);
        impl->psoPartMS     = makePSO(impl->dev, impl->lib, "VS_Part",   "PS_Part",     pvd, MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, samples, 1);

        impl->psoPrefilter  = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Prefilter",nil, MTLPixelFormatRGBA16Float, MTLPixelFormatInvalid,      1,       0);
        impl->psoDown       = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Down",     nil, MTLPixelFormatRGBA16Float, MTLPixelFormatInvalid,      1,       0);
        impl->psoUp         = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Up",       nil, MTLPixelFormatRGBA16Float, MTLPixelFormatInvalid,      1,       2);
        impl->psoDof        = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Dof",      nil, MTLPixelFormatRGBA16Float, MTLPixelFormatInvalid,      1,       0);
        impl->psoComposite  = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Composite",nil, MTLPixelFormatRGBA8Unorm,  MTLPixelFormatInvalid,      1,       0);
        impl->psoBlendRGBA  = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Blend",    nil, MTLPixelFormatRGBA8Unorm,  MTLPixelFormatInvalid,      1,       0);
        impl->psoBlendBGRA  = makePSO(impl->dev, impl->lib, "VS_Full",   "PS_Blend",    nil, MTLPixelFormatBGRA8Unorm,  MTLPixelFormatInvalid,      1,       0);

        auto makeDS = [&](MTLCompareFunction fn, BOOL write) {
            MTLDepthStencilDescriptor* dd = [[MTLDepthStencilDescriptor alloc] init];
            dd.depthCompareFunction = fn; dd.depthWriteEnabled = write;
            return [impl->dev newDepthStencilStateWithDescriptor:dd];
        };
        impl->dsWrite  = makeDS(MTLCompareFunctionGreaterEqual, YES);
        impl->dsRead   = makeDS(MTLCompareFunctionGreaterEqual, NO);
        impl->dsOff    = makeDS(MTLCompareFunctionAlways,       NO);
        impl->dsShadow = makeDS(MTLCompareFunctionLessEqual,    YES);

        {
            MTLSamplerDescriptor* sd = [[MTLSamplerDescriptor alloc] init];
            sd.minFilter = MTLSamplerMinMagFilterLinear; sd.magFilter = MTLSamplerMinMagFilterLinear;
            sd.mipFilter = MTLSamplerMipFilterNotMipmapped;
            sd.sAddressMode = sd.tAddressMode = sd.rAddressMode = MTLSamplerAddressModeClampToEdge;
            sd.compareFunction = MTLCompareFunctionLessEqual;
            impl->cmpSampler = [impl->dev newSamplerStateWithDescriptor:sd];
        }
        {
            MTLSamplerDescriptor* sd = [[MTLSamplerDescriptor alloc] init];
            sd.minFilter = MTLSamplerMinMagFilterLinear; sd.magFilter = MTLSamplerMinMagFilterLinear;
            sd.mipFilter = MTLSamplerMipFilterLinear;
            sd.sAddressMode = sd.tAddressMode = sd.rAddressMode = MTLSamplerAddressModeClampToEdge;
            impl->linSampler = [impl->dev newSamplerStateWithDescriptor:sd];
        }
        {
            MTLSamplerDescriptor* sd = [[MTLSamplerDescriptor alloc] init];
            sd.minFilter = MTLSamplerMinMagFilterLinear; sd.magFilter = MTLSamplerMinMagFilterLinear;
            sd.mipFilter = MTLSamplerMipFilterLinear;
            sd.sAddressMode = sd.tAddressMode = sd.rAddressMode = MTLSamplerAddressModeRepeat;
            sd.maxAnisotropy = 8;
            impl->wrapSampler = [impl->dev newSamplerStateWithDescriptor:sd];
        }

        // Tiny 1x1 fallback textures so no Metal texture slot is ever nil.
        {
            uint8_t zero[4] = {0, 0, 0, 0};
            MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:1 height:1 mipmapped:NO];
            d.usage = MTLTextureUsageShaderRead; d.storageMode = impl->dev.hasUnifiedMemory ? MTLStorageModeShared : MTLStorageModeManaged;
            impl->dummy2D = [impl->dev newTextureWithDescriptor:d];
            [impl->dummy2D replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:zero bytesPerRow:4];
            d.textureType = MTLTextureType2DArray; d.arrayLength = 1;
            impl->dummy2DArray = [impl->dev newTextureWithDescriptor:d];
            [impl->dummy2DArray replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 slice:0 withBytes:zero bytesPerRow:4 bytesPerImage:4];
        }

        impl->shadow = makeDepthTex(impl->dev, 2048, 2048, 1, 2, true);
        impl->shadowFrozen = makeDepthTex(impl->dev, 2048, 2048, 1, 2, true);
        impl->ensureBones(4096);
        impl->ensureInst(1024);

        matTex.load(g);
        textures = std::getenv("WP_NO_TEXTURES") == nullptr;
        resize(width, height);
    }
}

void Renderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    W = width; H = height;
    createTargets();
}

void Renderer::warmQualityShaders() {}

void Renderer::setQuality(Quality q) {
    if (q == quality) return;
    quality = q;
    if (W > 0 && H > 0) createTargets();
}

void Renderer::createTargets() {
    @autoreleasepool {
        impl->hasFrozenShadow = false;
        impl->hasFrozenRefl = false;
        impl->hdrMS = makeColorTex(impl->dev, W, H, MTLPixelFormatRGBA16Float, samples);
        impl->depthMS = makeDepthTex(impl->dev, W, H, samples);
        impl->hdr = makeColorTex(impl->dev, W, H, MTLPixelFormatRGBA16Float, 1);
        impl->reflection = makeColorTex(impl->dev, W / 2, H / 2, MTLPixelFormatRGBA16Float, 1);
        impl->reflFrozen = makeColorTex(impl->dev, W / 2, H / 2, MTLPixelFormatRGBA16Float, 1);
        impl->reflDepth = makeDepthTex(impl->dev, W / 2, H / 2, 1);
        for (int i = 0; i < 2; i++) impl->ldr[i] = makeColorTex(impl->dev, W, H, MTLPixelFormatRGBA8Unorm, 1);
        impl->blendOut = makeColorTex(impl->dev, W, H, MTLPixelFormatRGBA8Unorm, 1);
        impl->wipeTex = makeColorTex(impl->dev, W, H, MTLPixelFormatRGBA8Unorm, 1);
        impl->dofT = makeColorTex(impl->dev, W / 2, H / 2, MTLPixelFormatRGBA16Float, 1);
        int bw = W / 2, bh = H / 2;
        for (int i = 0; i < 6; i++) {
            impl->bloom[i] = makeColorTex(impl->dev, std::max(bw, 1), std::max(bh, 1), MTLPixelFormatRGBA16Float, 1);
            bw /= 2; bh /= 2;
        }
    }
}

void Renderer::render(const FrameDesc& f, int slot, uint32_t frameIndex, RenderReuse reuse) {
    @autoreleasepool {
        std::vector<int> order(f.draws.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const DrawItem &x = f.draws[size_t(a)], &y = f.draws[size_t(b)];
            bool dx = x.inst.alpha < .999f, dy = y.inst.alpha < .999f;
            return dx != dy ? dy : x.mesh < y.mesh;
        });

        // Per-call buffers for instances/bones so overlapping GPU frames never race.
        id<MTLBuffer> instBuf = [impl->dev newBufferWithLength:std::max<size_t>(order.size(), 1) * sizeof(GpuInstance) options:MTLResourceStorageModeShared];
        if (!order.empty()) {
            auto* inst = static_cast<GpuInstance*>([instBuf contents]);
            for (size_t k = 0; k < order.size(); k++) {
                const auto& d = f.draws[size_t(order[k])].inst; auto& g = inst[k];
                for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) g.r[r][q] = d.world.m[r][q];
                g.tint[0] = d.tint.x; g.tint[1] = d.tint.y; g.tint[2] = d.tint.z; g.tint[3] = d.alpha;
                g.mat[0] = float(d.material); g.mat[1] = float(d.boneOffset); g.mat[2] = d.emissive; g.mat[3] = d.variation;
            }
        }
        id<MTLBuffer> boneBuf = [impl->dev newBufferWithLength:std::max<size_t>(f.bones.size(), 1) * 48 options:MTLResourceStorageModeShared];
        if (!f.bones.empty()) {
            auto* rows = static_cast<float*>([boneBuf contents]);
            for (size_t b = 0; b < f.bones.size(); b++)
                for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) rows[b * 12 + r * 4 + q] = f.bones[b].m[r][q];
        }

        const float nearZ = 0.08f;
        M4 view = lensView(f.lens), proj = lensProjection(f.lens, nearZ), vp = proj * view;
        V3 eye = f.lens.pos + V3{0, f.lens.eye, 0};
        V3 L = normalize(f.sunDir);
        auto lightVP = [&](V3 focus, float R) {
            M4 lv = M4::lookAt(focus + L * (R * 3), focus, std::fabs(L.y) > .95f ? V3{0, 0, 1} : V3{0, 1, 0});
            return M4::ortho(-R, R, -R, R, 0.1f, R * 6) * lv;
        };
        M4 svp[2] = {lightVP(f.shadowFocus, f.shadowRadius), lightVP(f.shadowFarFocus, f.shadowFarRadius)};
        const bool wantFrozen = (reuse == RenderReuse::Frozen);
        const bool useFrozenShadow = wantFrozen && impl->hasFrozenShadow;
        const bool useFrozenRefl = wantFrozen && (!f.reflections || impl->hasFrozenRefl);
        const bool captureShadow = (reuse == RenderReuse::Capture) || (wantFrozen && !impl->hasFrozenShadow);
        const bool captureRefl = (reuse == RenderReuse::Capture) || (wantFrozen && f.reflections && !impl->hasFrozenRefl);
        if (useFrozenShadow) { svp[0] = impl->frozenSvp[0]; svp[1] = impl->frozenSvp[1]; }

        struct Sphere { V3 c; float r; };
        std::vector<Sphere> bound(order.size());
        for (size_t k = 0; k < order.size(); k++) {
            const DrawItem& d = f.draws[size_t(order[k])]; const M4& w = d.inst.world;
            if (d.inst.boneOffset >= 0) { bound[k] = {{}, -1}; continue; }
            float sx = length(V3{w.m[0][0], w.m[1][0], w.m[2][0]}), sy = length(V3{w.m[0][1], w.m[1][1], w.m[2][1]}), sz = length(V3{w.m[0][2], w.m[1][2], w.m[2][2]});
            bound[k] = {w.point((d.mesh->lo + d.mesh->hi) * .5f), length(d.mesh->hi - d.mesh->lo) * .5f * std::max(sx, std::max(sy, sz))};
        }
        auto cullMask = [&](const M4& m, std::vector<char>& vis) {
            float pl[6][4]; const float sg[6] = {1, -1, 1, -1, 0, -1}; const int ax[6] = {0, 0, 1, 1, 2, 2};
            for (int p = 0; p < 6; p++) for (int q = 0; q < 4; q++) pl[p][q] = (p == 4 ? 0.f : m.m[3][q]) + sg[p] * m.m[ax[p]][q] + (p == 4 ? m.m[2][q] : 0.f);
            vis.assign(order.size(), 1);
            for (size_t k = 0; k < order.size(); k++) {
                const Sphere& s = bound[k]; if (s.r < 0) continue;
                for (int p = 0; p < 6; p++) {
                    float n = std::sqrt(pl[p][0]*pl[p][0] + pl[p][1]*pl[p][1] + pl[p][2]*pl[p][2]);
                    if (n < 1e-6f) continue;
                    if ((pl[p][0]*s.c.x + pl[p][1]*s.c.y + pl[p][2]*s.c.z + pl[p][3]) / n < -s.r) { vis[k] = 0; break; }
                }
            }
        };

        id<MTLTexture> backdropTex = f.backdrop.id > 0 ? (__bridge id<MTLTexture>)backdropTexture(*gpu, f.backdrop.id) : nil;
        id<MTLTexture> backdropAnim = f.backdrop.id > 0 ? (__bridge id<MTLTexture>)backdropAnimTexture(*gpu, f.backdrop.id) : nil;
        id<MTLTexture> treeTex = (__bridge id<MTLTexture>)treeCardsTexture(*gpu);
        id<MTLTexture> signTex = (__bridge id<MTLTexture>)signCardsTexture(*gpu);
        id<MTLTexture> matAlb = (__bridge id<MTLTexture>)matTex.albedo;
        id<MTLTexture> matSurf = (__bridge id<MTLTexture>)matTex.surface;

        auto makeSceneCB = [&](const M4& viewProj, V3 cam, bool reflectPass) {
            SceneCB cb{};
            put(cb.viewProj, viewProj); put(cb.invViewProj, inverse4(viewProj)); put(cb.shadowVP[0], svp[0]); put(cb.shadowVP[1], svp[1]);
            put4(cb.camPos, cam, wrapShaderTime(f.time)); put4(cb.sunDir, L, float(int(f.style)));
            put4(cb.sunColor, f.sunColor, f.flicker); put4(cb.skyAmb, f.skyAmbient, f.stepTime); put4(cb.groundAmb, f.groundAmbient, f.snowfall);
            put4(cb.rimColor, f.rimColor, f.wind); put4(cb.fogColor, f.fog.color, f.fog.density);
            cb.fogParams[0] = f.fog.heightFalloff; cb.fogParams[1] = f.fog.startDist; cb.fogParams[2] = f.waterLevel; cb.fogParams[3] = reflectPass ? 1.f : 0.f;
            cb.screen[0] = float(reflectPass ? W / 2 : W); cb.screen[1] = float(reflectPass ? H / 2 : H); cb.screen[2] = 1.f / W; cb.screen[3] = 1.f / H;
            cb.lensP[0] = f.lens.focal; cb.lensP[1] = f.lens.horizon; cb.lensP[2] = f.lens.eye; cb.lensP[3] = f.reflections ? 1.f : 0.f;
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
            cb.backdropA[0] = bd.x0; cb.backdropA[1] = bd.y0; cb.backdropA[2] = bd.scale; cb.backdropA[3] = backdropTex ? 1.f : 0.f;
            put4(cb.backdropB, bd.tint * (bd.exposure / std::max(f.post.exposure, 1e-3f)), bd.sun);
            cb.backdropC[0] = bd.focal > 0 ? bd.focal : f.lens.focal; cb.backdropC[1] = bd.focal > 0 ? bd.horizon : f.lens.horizon;
            cb.backdropC[2] = bd.saturation; cb.backdropC[3] = 1.f / float(shadowSize);
            return cb;
        };

        auto bindSceneResources = [&](id<MTLRenderCommandEncoder> enc, const SceneCB& cb, bool reflectPass) {
            [enc setVertexBytes:&cb length:sizeof(cb) atIndex:0];
            [enc setFragmentBytes:&cb length:sizeof(cb) atIndex:0];
            [enc setVertexBuffer:boneBuf offset:0 atIndex:1];
            [enc setFragmentSamplerState:impl->cmpSampler atIndex:10];
            [enc setFragmentSamplerState:impl->linSampler atIndex:11];
            [enc setFragmentSamplerState:impl->wrapSampler atIndex:12];
            id<MTLTexture> shTex = useFrozenShadow ? impl->shadowFrozen : impl->shadow;
            id<MTLTexture> rfTex = reflectPass ? impl->dummy2D : (useFrozenRefl ? impl->reflFrozen : impl->reflection);
            [enc setFragmentTexture:shTex atIndex:2];
            [enc setFragmentTexture:rfTex ? rfTex : impl->dummy2D atIndex:3];
            [enc setFragmentTexture:matAlb ? matAlb : impl->dummy2DArray atIndex:4];
            [enc setFragmentTexture:matSurf ? matSurf : impl->dummy2DArray atIndex:5];
            [enc setFragmentTexture:backdropTex ? backdropTex : impl->dummy2D atIndex:6];
            [enc setFragmentTexture:treeTex ? treeTex : impl->dummy2DArray atIndex:7];
            [enc setFragmentTexture:backdropAnim ? backdropAnim : impl->dummy2D atIndex:8];
            [enc setFragmentTexture:signTex ? signTex : impl->dummy2DArray atIndex:9];
        };

        auto drawMeshRuns = [&](id<MTLRenderCommandEncoder> enc, bool depthOnly, bool msaa, const std::vector<char>* vis) {
            [enc setVertexBuffer:instBuf offset:0 atIndex:29];
            auto shown = [&](size_t i) { return !vis || (*vis)[i]; };
            size_t k = 0;
            while (k < order.size()) {
                if (!shown(k)) { k++; continue; }
                const DrawItem& d0 = f.draws[size_t(order[k])]; const GpuMesh* m = d0.mesh;
                bool dither = d0.inst.alpha < .999f; size_t start = k;
                while (k < order.size() && shown(k) && f.draws[size_t(order[k])].mesh == m && (f.draws[size_t(order[k])].inst.alpha < .999f) == dither) k++;
                id<MTLRenderPipelineState> pso = depthOnly
                    ? ((dither || m->cutout) ? (msaa ? impl->psoDepthClipMS : impl->psoDepthClip1) : (msaa ? impl->psoDepthPreMS : impl->psoDepthPre1))
                    : (msaa ? impl->psoMeshMS : impl->psoMesh1);
                [enc setRenderPipelineState:pso];
                id<MTLBuffer> vb = (__bridge id<MTLBuffer>)m->vb;
                id<MTLBuffer> ib = (__bridge id<MTLBuffer>)m->ib;
                [enc setVertexBuffer:vb offset:0 atIndex:28];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:NSUInteger(m->count)
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ib
                         indexBufferOffset:0
                             instanceCount:NSUInteger(k - start)
                                baseVertex:0
                              baseInstance:NSUInteger(start)];
            }
        };

        id<MTLCommandBuffer> cmd = [impl->queue commandBuffer];
        std::vector<char> visMask;

        // ---- 1. Shadow cascades (2 slices of 2048^2)
        if (!useFrozenShadow) {
            for (int cIdx = 0; cIdx < 2; cIdx++) {
                cullMask(svp[cIdx], visMask);
                std::vector<int> casters; casters.reserve(order.size());
                for (size_t q = 0; q < order.size(); q++) if (visMask[q] && f.draws[size_t(order[q])].shadow) casters.push_back(int(q));

                MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
                rpd.depthAttachment.texture = impl->shadow;
                rpd.depthAttachment.slice = NSUInteger(cIdx);
                rpd.depthAttachment.loadAction = MTLLoadActionClear;
                rpd.depthAttachment.storeAction = MTLStoreActionStore;
                rpd.depthAttachment.clearDepth = 1.0;

                id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
                [enc setViewport:MTLViewport{0, 0, 2048, 2048, 0, 1}];
                [enc setCullMode:MTLCullModeNone];
                [enc setDepthBias:800.f slopeScale:2.0f clamp:0.01f];
                [enc setDepthStencilState:impl->dsShadow];
                [enc setRenderPipelineState:impl->psoShadow];
                SceneCB cb = makeSceneCB(svp[cIdx], eye, false);
                [enc setVertexBytes:&cb length:sizeof(cb) atIndex:0];
                [enc setVertexBuffer:boneBuf offset:0 atIndex:1];
                [enc setVertexBuffer:instBuf offset:0 atIndex:29];
                size_t j = 0;
                while (j < casters.size()) {
                    size_t s = j; const GpuMesh* m = f.draws[size_t(order[size_t(casters[j])])].mesh;
                    while (j < casters.size() && casters[j] == casters[s] + int(j - s) && f.draws[size_t(order[size_t(casters[j])])].mesh == m) j++;
                    [enc setVertexBuffer:(__bridge id<MTLBuffer>)m->vb offset:0 atIndex:28];
                    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                    indexCount:NSUInteger(m->count)
                                     indexType:MTLIndexTypeUInt32
                                   indexBuffer:(__bridge id<MTLBuffer>)m->ib
                             indexBufferOffset:0
                                 instanceCount:NSUInteger(j - s)
                                    baseVertex:0
                                  baseInstance:NSUInteger(casters[s])];
                }
                [enc endEncoding];
            }
            if (captureShadow) {
                id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
                for (int cIdx = 0; cIdx < 2; cIdx++)
                    [blit copyFromTexture:impl->shadow sourceSlice:NSUInteger(cIdx) sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                               sourceSize:MTLSizeMake(2048, 2048, 1)
                                toTexture:impl->shadowFrozen destinationSlice:NSUInteger(cIdx) destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
                [blit endEncoding];
                impl->frozenSvp[0] = svp[0]; impl->frozenSvp[1] = svp[1]; impl->hasFrozenShadow = true;
            }
        }

        // ---- 2. Optional planar reflection (half-res, 1x MSAA)
        if (f.reflections && !useFrozenRefl) {
            M4 R; R.m[1][1] = -1; R.m[1][3] = 2 * f.waterLevel;
            V3 reye{eye.x, 2 * f.waterLevel - eye.y, eye.z};
            SceneCB cb = makeSceneCB(vp * R, reye, true);
            cullMask(vp * R, visMask);

            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            rpd.colorAttachments[0].texture = impl->reflection;
            rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
            rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
            rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
            rpd.depthAttachment.texture = impl->reflDepth;
            rpd.depthAttachment.loadAction = MTLLoadActionClear;
            rpd.depthAttachment.storeAction = MTLStoreActionDontCare;
            rpd.depthAttachment.clearDepth = 0.0;

            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc setViewport:MTLViewport{0, 0, double(W / 2), double(H / 2), 0, 1}];
            [enc setCullMode:MTLCullModeNone];
            bindSceneResources(enc, cb, true);
            [enc setDepthStencilState:impl->dsOff];
            [enc setRenderPipelineState:impl->psoSky1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [enc setDepthStencilState:impl->dsWrite];
            drawMeshRuns(enc, true, false, &visMask);
            [enc setDepthStencilState:impl->dsRead];
            drawMeshRuns(enc, false, false, &visMask);
            [enc endEncoding];

            if (captureRefl) {
                id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
                [blit copyFromTexture:impl->reflection sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                           sourceSize:MTLSizeMake(NSUInteger(W / 2), NSUInteger(H / 2), 1)
                            toTexture:impl->reflFrozen destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
                [blit endEncoding];
                impl->hasFrozenRefl = true;
            }
        } else if (captureRefl && !f.reflections) {
            impl->hasFrozenRefl = false;
        }

        // ---- 3. Main HDR pass (4x MSAA -> hardware resolve into impl->hdr)
        {
            SceneCB cb = makeSceneCB(vp, eye, false);
            cullMask(vp, visMask);
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            if (samples > 1) {
                rpd.colorAttachments[0].texture = impl->hdrMS;
                rpd.colorAttachments[0].resolveTexture = impl->hdr;
                rpd.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
            } else {
                rpd.colorAttachments[0].texture = impl->hdr;
                rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
            }
            rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
            rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
            rpd.depthAttachment.texture = impl->depthMS;
            rpd.depthAttachment.loadAction = MTLLoadActionClear;
            rpd.depthAttachment.storeAction = MTLStoreActionDontCare;
            rpd.depthAttachment.clearDepth = 0.0;

            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc setViewport:MTLViewport{0, 0, double(W), double(H), 0, 1}];
            [enc setCullMode:MTLCullModeNone];
            bindSceneResources(enc, cb, false);

            // Sky
            [enc setDepthStencilState:impl->dsOff];
            [enc setRenderPipelineState:impl->psoSkyMS];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];

            // Depth pre-pass + shaded meshes
            [enc setDepthStencilState:impl->dsWrite];
            drawMeshRuns(enc, true, true, &visMask);
            [enc setDepthStencilState:impl->dsRead];
            drawMeshRuns(enc, false, true, &visMask);

            // Snowfall + sorted CPU particles
            if (f.snowfall > 0.01f) {
                [enc setRenderPipelineState:impl->psoSnowMS];
                [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:NSUInteger(9000 * std::min(f.snowfall, 1.f))];
            }
            if (!f.particles.empty()) {
                std::vector<int> po(f.particles.size()); for (size_t i = 0; i < po.size(); i++) po[i] = int(i);
                std::sort(po.begin(), po.end(), [&](int a, int b) { return f.particles[size_t(a)].pos.z < f.particles[size_t(b)].pos.z; });
                id<MTLBuffer> pbuf = [impl->dev newBufferWithLength:po.size() * sizeof(GpuParticle) options:MTLResourceStorageModeShared];
                auto* ps = static_cast<GpuParticle*>([pbuf contents]);
                for (size_t i = 0; i < po.size(); i++) {
                    const auto& p = f.particles[size_t(po[i])]; auto& g = ps[i];
                    put4(g.posSize, p.pos, p.size); put4(g.col, p.color, p.alpha); g.kind[0] = float(p.kind);
                }
                [enc setRenderPipelineState:impl->psoPartMS];
                [enc setVertexBuffer:pbuf offset:0 atIndex:29];
                [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:NSUInteger(po.size())];
            }
            [enc endEncoding];
        }

        // ---- 4. Post-processing (Bloom -> DoF -> ACES Composite -> ldr[slot])
        PostCB pc{};
        const auto& P = f.post;
        pc.grade0[0] = P.exposure; pc.grade0[1] = P.bloom; pc.grade0[2] = P.vignette; pc.grade0[3] = P.grain;
        pc.grade1[0] = P.saturation; pc.grade1[1] = P.contrast; pc.grade1[2] = float(int(f.style)); pc.grade1[3] = wrapShaderTime(f.time);
        put4(pc.lift, P.lift, P.focusDist); put4(pc.gain, P.gain, P.focusRange);
        pc.dof[0] = P.dofAmount * (W / 1280.f); pc.dof[1] = P.tiltShift; pc.dof[2] = P.weave; pc.dof[3] = 0;
        pc.frame[0] = float(frameIndex % 65536u);

        auto runPost = [&](id<MTLRenderPipelineState> pso, id<MTLTexture> dst, id<MTLTexture> s0, id<MTLTexture> s1, id<MTLTexture> s2, bool additive) {
            pc.texel[0] = 1.f / float([s0 width]); pc.texel[1] = 1.f / float([s0 height]);
            pc.texel[2] = float([s0 width]); pc.texel[3] = float([s0 height]);
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            rpd.colorAttachments[0].texture = dst;
            rpd.colorAttachments[0].loadAction = additive ? MTLLoadActionLoad : MTLLoadActionDontCare;
            rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc setViewport:MTLViewport{0, 0, double([dst width]), double([dst height]), 0, 1}];
            [enc setRenderPipelineState:pso];
            [enc setVertexBytes:&pc length:sizeof(pc) atIndex:0];
            [enc setFragmentBytes:&pc length:sizeof(pc) atIndex:0];
            [enc setFragmentSamplerState:impl->linSampler atIndex:11];
            [enc setFragmentTexture:s0 ? s0 : impl->dummy2D atIndex:1];
            [enc setFragmentTexture:s1 ? s1 : impl->dummy2D atIndex:2];
            [enc setFragmentTexture:s2 ? s2 : impl->dummy2D atIndex:3];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [enc endEncoding];
        };

        runPost(impl->psoPrefilter, impl->bloom[0], impl->hdr, nil, nil, false);
        for (int k = 1; k < 6; k++) runPost(impl->psoDown, impl->bloom[k], impl->bloom[k - 1], nil, nil, false);
        for (int k = 5; k > 0; k--) runPost(impl->psoUp, impl->bloom[k - 1], impl->bloom[k], nil, nil, true);
        if (P.dofAmount > 0) runPost(impl->psoDof, impl->dofT, impl->hdr, nil, nil, false);
        runPost(impl->psoComposite, impl->ldr[slot], impl->hdr, impl->bloom[0], impl->dofT, false);

        [cmd commit];
    }
}

void Renderer::renderWipe(const FrameDesc& f, uint32_t frameIndex) {
    @autoreleasepool {
        id<MTLCommandBuffer> cmd = [impl->queue commandBuffer];
        if (f.draws.empty()) {
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            rpd.colorAttachments[0].texture = impl->wipeTex;
            rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
            rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
            rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc endEncoding];
            [cmd commit];
            return;
        }
        std::vector<int> order(f.draws.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const DrawItem &x = f.draws[size_t(a)], &y = f.draws[size_t(b)];
            bool dx = x.inst.alpha < .999f, dy = y.inst.alpha < .999f;
            return dx != dy ? dy : x.mesh < y.mesh;
        });

        id<MTLBuffer> instBuf = [impl->dev newBufferWithLength:order.size() * sizeof(GpuInstance) options:MTLResourceStorageModeShared];
        auto* inst = static_cast<GpuInstance*>([instBuf contents]);
        for (size_t k = 0; k < order.size(); k++) {
            const auto& d = f.draws[size_t(order[k])].inst; auto& g = inst[k];
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) g.r[r][q] = d.world.m[r][q];
            g.tint[0] = d.tint.x; g.tint[1] = d.tint.y; g.tint[2] = d.tint.z; g.tint[3] = d.alpha;
            g.mat[0] = float(d.material); g.mat[1] = float(d.boneOffset); g.mat[2] = d.emissive; g.mat[3] = d.variation;
        }
        id<MTLBuffer> boneBuf = [impl->dev newBufferWithLength:std::max<size_t>(f.bones.size(), 1) * 48 options:MTLResourceStorageModeShared];
        if (!f.bones.empty()) {
            auto* rows = static_cast<float*>([boneBuf contents]);
            for (size_t b = 0; b < f.bones.size(); b++)
                for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) rows[b * 12 + r * 4 + q] = f.bones[b].m[r][q];
        }

        const float nearZ = 0.08f;
        M4 view = lensView(f.lens), proj = lensProjection(f.lens, nearZ), vp = proj * view;
        V3 eye = f.lens.pos + V3{0, f.lens.eye, 0};
        V3 L = normalize(f.sunDir);
        M4 lv = M4::lookAt(f.shadowFocus + L * (f.shadowRadius * 3), f.shadowFocus, std::fabs(L.y) > .95f ? V3{0, 0, 1} : V3{0, 1, 0});
        M4 svp0 = M4::ortho(-f.shadowRadius, f.shadowRadius, -f.shadowRadius, f.shadowRadius, 0.1f, f.shadowRadius * 6) * lv;

        auto makeCB = [&](const M4& viewProj, V3 cam, bool shadowsOn) {
            SceneCB cb{};
            put(cb.viewProj, viewProj); put(cb.invViewProj, inverse4(viewProj)); put(cb.shadowVP[0], svp0); put(cb.shadowVP[1], svp0);
            put4(cb.camPos, cam, float(f.time)); put4(cb.sunDir, L, float(int(f.style)));
            put4(cb.sunColor, f.sunColor, f.flicker); put4(cb.skyAmb, f.skyAmbient, f.stepTime); put4(cb.groundAmb, f.groundAmbient, 0);
            put4(cb.rimColor, f.rimColor, 0); put4(cb.fogColor, f.fog.color, 0);
            cb.fogParams[1] = 1000;
            cb.screen[0] = float(W); cb.screen[1] = float(H); cb.screen[2] = 1.f / W; cb.screen[3] = 1.f / H;
            cb.lensP[0] = f.lens.focal; cb.lensP[1] = f.lens.horizon; cb.lensP[2] = f.lens.eye;
            size_t nl = std::min<size_t>(f.lights.size(), size_t(kMaxLights));
            for (size_t i = 0; i < nl; i++) { put4(cb.lightPos[i], f.lights[i].pos, f.lights[i].radius); put4(cb.lightCol[i], f.lights[i].color, f.lights[i].flicker); }
            cb.counts[0] = float(nl); cb.counts[1] = 1.f; cb.counts[2] = shadowsOn ? 1.f : 0.f; cb.counts[3] = textures && matTex.loaded > 0 ? 1.f : 0.f;
            return cb;
        };

        // Shadow slice 0
        {
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            rpd.depthAttachment.texture = impl->shadow; rpd.depthAttachment.slice = 0;
            rpd.depthAttachment.loadAction = MTLLoadActionClear; rpd.depthAttachment.storeAction = MTLStoreActionStore; rpd.depthAttachment.clearDepth = 1.0;
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc setViewport:MTLViewport{0, 0, 2048, 2048, 0, 1}];
            [enc setCullMode:MTLCullModeNone]; [enc setDepthBias:800.f slopeScale:2.0f clamp:0.01f];
            [enc setDepthStencilState:impl->dsShadow]; [enc setRenderPipelineState:impl->psoShadow];
            SceneCB cb = makeCB(svp0, eye, false);
            [enc setVertexBytes:&cb length:sizeof(cb) atIndex:0];
            [enc setVertexBuffer:boneBuf offset:0 atIndex:1]; [enc setVertexBuffer:instBuf offset:0 atIndex:29];
            for (size_t k = 0; k < order.size(); ) {
                size_t s0 = k; const GpuMesh* m = f.draws[size_t(order[k])].mesh;
                while (k < order.size() && f.draws[size_t(order[k])].mesh == m) k++;
                [enc setVertexBuffer:(__bridge id<MTLBuffer>)m->vb offset:0 atIndex:28];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:NSUInteger(m->count) indexType:MTLIndexTypeUInt32
                               indexBuffer:(__bridge id<MTLBuffer>)m->ib indexBufferOffset:0 instanceCount:NSUInteger(k - s0) baseVertex:0 baseInstance:NSUInteger(s0)];
            }
            [enc endEncoding];
        }

        // Main wipe actor pass into transparent hdrMS -> hdr
        {
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            if (samples > 1) { rpd.colorAttachments[0].texture = impl->hdrMS; rpd.colorAttachments[0].resolveTexture = impl->hdr; rpd.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve; }
            else { rpd.colorAttachments[0].texture = impl->hdr; rpd.colorAttachments[0].storeAction = MTLStoreActionStore; }
            rpd.colorAttachments[0].loadAction = MTLLoadActionClear; rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
            rpd.depthAttachment.texture = impl->depthMS; rpd.depthAttachment.loadAction = MTLLoadActionClear; rpd.depthAttachment.storeAction = MTLStoreActionDontCare; rpd.depthAttachment.clearDepth = 0.0;
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc setViewport:MTLViewport{0, 0, double(W), double(H), 0, 1}]; [enc setCullMode:MTLCullModeNone];
            SceneCB cb = makeCB(vp, eye, true);
            [enc setVertexBytes:&cb length:sizeof(cb) atIndex:0]; [enc setFragmentBytes:&cb length:sizeof(cb) atIndex:0];
            [enc setVertexBuffer:boneBuf offset:0 atIndex:1]; [enc setVertexBuffer:instBuf offset:0 atIndex:29];
            [enc setFragmentSamplerState:impl->cmpSampler atIndex:10];
            [enc setFragmentSamplerState:impl->linSampler atIndex:11];
            [enc setFragmentSamplerState:impl->wrapSampler atIndex:12];
            [enc setFragmentTexture:impl->shadow atIndex:2];
            [enc setFragmentTexture:impl->dummy2D atIndex:3];
            [enc setFragmentTexture:matTex.albedo ? (__bridge id<MTLTexture>)matTex.albedo : impl->dummy2DArray atIndex:4];
            [enc setFragmentTexture:matTex.surface ? (__bridge id<MTLTexture>)matTex.surface : impl->dummy2DArray atIndex:5];
            [enc setFragmentTexture:impl->dummy2D atIndex:6];
            [enc setFragmentTexture:impl->dummy2DArray atIndex:7];
            [enc setFragmentTexture:impl->dummy2D atIndex:8];
            [enc setFragmentTexture:impl->dummy2DArray atIndex:9];

            auto drawAll = [&](bool depthOnly) {
                for (size_t k = 0; k < order.size(); ) {
                    const DrawItem& d0 = f.draws[size_t(order[k])]; const GpuMesh* m = d0.mesh; bool dither = d0.inst.alpha < .999f; size_t s0 = k;
                    while (k < order.size() && f.draws[size_t(order[k])].mesh == m && (f.draws[size_t(order[k])].inst.alpha < .999f) == dither) k++;
                    [enc setRenderPipelineState:depthOnly ? ((dither || m->cutout) ? impl->psoDepthClipMS : impl->psoDepthPreMS) : impl->psoMeshMS];
                    [enc setVertexBuffer:(__bridge id<MTLBuffer>)m->vb offset:0 atIndex:28];
                    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:NSUInteger(m->count) indexType:MTLIndexTypeUInt32
                                   indexBuffer:(__bridge id<MTLBuffer>)m->ib indexBufferOffset:0 instanceCount:NSUInteger(k - s0) baseVertex:0 baseInstance:NSUInteger(s0)];
                }
            };
            [enc setDepthStencilState:impl->dsWrite]; drawAll(true);
            [enc setDepthStencilState:impl->dsRead];  drawAll(false);
            [enc endEncoding];
        }

        // Composite wipeTex
        {
            PostCB pc{};
            pc.texel[0] = 1.f / W; pc.texel[1] = 1.f / H; pc.texel[2] = float(W); pc.texel[3] = float(H);
            const auto& P = f.post;
            pc.grade0[0] = P.exposure; pc.grade0[3] = P.grain;
            pc.grade1[0] = P.saturation; pc.grade1[1] = P.contrast; pc.grade1[2] = float(int(f.style)); pc.grade1[3] = wrapShaderTime(f.time);
            put4(pc.lift, P.lift, P.focusDist); put4(pc.gain, P.gain, P.focusRange);
            pc.frame[0] = float(frameIndex % 65536u); pc.frame[1] = 1.f;
            MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
            rpd.colorAttachments[0].texture = impl->wipeTex;
            rpd.colorAttachments[0].loadAction = MTLLoadActionDontCare; rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
            [enc setViewport:MTLViewport{0, 0, double(W), double(H), 0, 1}];
            [enc setRenderPipelineState:impl->psoComposite];
            [enc setVertexBytes:&pc length:sizeof(pc) atIndex:0]; [enc setFragmentBytes:&pc length:sizeof(pc) atIndex:0];
            [enc setFragmentSamplerState:impl->linSampler atIndex:11];
            [enc setFragmentTexture:impl->hdr atIndex:1];
            [enc setFragmentTexture:impl->dummy2D atIndex:2];
            [enc setFragmentTexture:impl->dummy2D atIndex:3];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [enc endEncoding];
        }
        [cmd commit];
    }
}

void Renderer::present(GpuTextureHandle dstTex, void* drawable, int vx, int vy, int vw, int vh, const TransitionParams& tr) {
    @autoreleasepool {
        id<MTLTexture> dst = (__bridge id<MTLTexture>)dstTex;
        PostCB pc{};
        pc.texel[0] = 1.f / W; pc.texel[1] = 1.f / H; pc.texel[2] = float(W); pc.texel[3] = float(H);
        pc.grade1[2] = float(int(tr.style));
        pc.grade1[3] = wrapShaderTime(tr.time);
        pc.dof[3] = tr.progress;
        pc.frame[0] = tr.progress;
        pc.frame[1] = float(tr.id);
        pc.frame[2] = tr.seed;
        pc.frame[3] = float(W) / std::max(float(H), 1.f);
        for (int k = 0; k < 4; ++k) pc.transitionExtra[k] = tr.extra[k];

        id<MTLCommandBuffer> cmd = [impl->queue commandBuffer];
        MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        rpd.colorAttachments[0].texture = dst;
        rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
        rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
        rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);

        id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
        [enc setViewport:MTLViewport{double(vx), double(vy), double(vw), double(vh), 0, 1}];
        bool isBgra = ([dst pixelFormat] == MTLPixelFormatBGRA8Unorm || [dst pixelFormat] == MTLPixelFormatBGRA8Unorm_sRGB);
        [enc setRenderPipelineState:isBgra ? impl->psoBlendBGRA : impl->psoBlendRGBA];
        [enc setVertexBytes:&pc length:sizeof(pc) atIndex:0];
        [enc setFragmentBytes:&pc length:sizeof(pc) atIndex:0];
        [enc setFragmentSamplerState:impl->linSampler atIndex:11];
        [enc setFragmentTexture:impl->ldr[0] atIndex:1];
        [enc setFragmentTexture:impl->ldr[1] atIndex:2];
        [enc setFragmentTexture:tr.hasWipe ? impl->wipeTex : impl->dummy2D atIndex:3];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [enc endEncoding];

        if (drawable) [cmd presentDrawable:(__bridge id<MTLDrawable>)drawable];
        [cmd commit];
    }
}

void Renderer::presentOffscreen(const TransitionParams& tr) {
    present((__bridge GpuTextureHandle)impl->blendOut, nullptr, 0, 0, W, H, tr);
}

void Renderer::readbackTransition(const TransitionParams& tr, std::vector<uint8_t>& rgba) {
    @autoreleasepool {
        presentOffscreen(tr);
        size_t rowBytes = size_t(W) * 4;
        id<MTLBuffer> staging = [impl->dev newBufferWithLength:rowBytes * size_t(H) options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> cmd = [impl->queue commandBuffer];
        id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
        [blit copyFromTexture:impl->blendOut sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(NSUInteger(W), NSUInteger(H), 1)
                     toBuffer:staging destinationOffset:0 destinationBytesPerRow:NSUInteger(rowBytes)
       destinationBytesPerImage:NSUInteger(rowBytes * size_t(H))];
        [blit endEncoding];
        [cmd commit];
        [cmd waitUntilCompleted];
        rgba.resize(rowBytes * size_t(H));
        memcpy(rgba.data(), [staging contents], rgba.size());
    }
}

void Renderer::readback(int slot, std::vector<uint8_t>& rgba) {
    @autoreleasepool {
        size_t rowBytes = size_t(W) * 4;
        id<MTLBuffer> staging = [impl->dev newBufferWithLength:rowBytes * size_t(H) options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> cmd = [impl->queue commandBuffer];
        id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
        [blit copyFromTexture:impl->ldr[slot] sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(NSUInteger(W), NSUInteger(H), 1)
                     toBuffer:staging destinationOffset:0 destinationBytesPerRow:NSUInteger(rowBytes)
       destinationBytesPerImage:NSUInteger(rowBytes * size_t(H))];
        [blit endEncoding];
        [cmd commit];
        [cmd waitUntilCompleted];
        rgba.resize(rowBytes * size_t(H));
        memcpy(rgba.data(), [staging contents], rgba.size());
    }
}

} // namespace wp
