// Linux OpenGL 4.5 Core implementation of wp::Renderer — matches D3D11/Metal pass-for-pass using
// glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE) + spirv-cross (--version 450 --no-es --flip-vert-y) GLSL shaders.
#include "gl_loader.hpp"
#include "../render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace wp {

void ensureGLMeshUploaded(const GpuMesh* m, GLuint& outVB, GLuint& outIB);

namespace {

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
struct GpuInstance { float r[3][4]; float tint[4]; float mat[4]; };
struct GpuParticle { float posSize[4]; float col[4]; float kind[4]; };

float wrapShaderTime(double t) { double w = std::fmod(t, 3600.0); return float(w < 0 ? w + 3600.0 : w); }
void put(float* d, const M4& m) { M4 t = m.transposed(); memcpy(d, t.m, 64); }
void put4(float* d, V3 v, float w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; }
GLuint texId(GpuTextureHandle h) { return GLuint(uintptr_t(h)); }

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

std::string loadText(const std::string& rel) {
    std::string p = macResourcePath(rel);
    std::ifstream f(p);
    if (!f) throw std::runtime_error("Cannot open GLSL shader: " + p);
    std::ostringstream ss; ss << f.rdbuf();
    return ss.str();
}

GLuint compileStage(GLenum type, const std::string& name) {
    std::string src = loadText("shaders_gl/" + name + ".glsl");
    const char* ptr = src.c_str();
    GLuint sh = gl::CreateShader(type);
    gl::ShaderSource(sh, 1, &ptr, nullptr);
    gl::CompileShader(sh);
    GLint ok = 0;
    gl::GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]{};
        gl::GetShaderInfoLog(sh, sizeof(log), nullptr, log);
        gl::DeleteShader(sh);
        throw std::runtime_error("GLSL compile error (" + name + "): " + log);
    }
    return sh;
}

int samplerUnitForName(const std::string& name) {
    // Match spirv-cross combined image sampler names (SPIRV_Cross_Combined<tex><samp>) to fixed texture units.
    if (name.find("shadowMap") != std::string::npos) return 2;
    if (name.find("reflectionTex") != std::string::npos) return 3;
    if (name.find("matAlb") != std::string::npos) return 4;
    if (name.find("matSurf") != std::string::npos) return 5;
    if (name.find("backdropTex") != std::string::npos) return 6;
    if (name.find("treeTex") != std::string::npos) return 7;
    if (name.find("backdropAnim") != std::string::npos) return 8;
    if (name.find("signTex") != std::string::npos) return 9;
    if (name.find("src0") != std::string::npos) return 1;
    if (name.find("src1") != std::string::npos) return 2;
    if (name.find("src2") != std::string::npos) return 3;
    return -1;
}

GLuint linkProgram(const std::string& vsName, const std::string& fsName) {
    GLuint vs = compileStage(GL_VERTEX_SHADER, vsName);
    GLuint fs = 0;
    if (!fsName.empty()) fs = compileStage(GL_FRAGMENT_SHADER, fsName);
    else {
        // Minimal empty fragment shader for depth-only shadow/prepass programs.
        const char* emptyFs = "#version 450 core\nvoid main() {}\n";
        fs = gl::CreateShader(GL_FRAGMENT_SHADER);
        gl::ShaderSource(fs, 1, &emptyFs, nullptr);
        gl::CompileShader(fs);
    }
    GLuint prog = gl::CreateProgram();
    gl::AttachShader(prog, vs);
    gl::AttachShader(prog, fs);
    gl::LinkProgram(prog);
    gl::DeleteShader(vs);
    gl::DeleteShader(fs);
    GLint ok = 0;
    gl::GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]{};
        gl::GetProgramInfoLog(prog, sizeof(log), nullptr, log);
        gl::DeleteProgram(prog);
        throw std::runtime_error("GLSL link error (" + vsName + "/" + fsName + "): " + log);
    }
    // Bind combined sampler uniforms to their fixed texture units.
    gl::UseProgram(prog);
    GLint nUni = 0;
    gl::GetProgramiv(prog, GL_ACTIVE_UNIFORMS, &nUni);
    for (GLint i = 0; i < nUni; i++) {
        char uname[256]{}; GLsizei ulen = 0; GLint usize = 0; GLenum utype = 0;
        gl::GetActiveUniform(prog, GLuint(i), sizeof(uname), &ulen, &usize, &utype, uname);
        int unit = samplerUnitForName(uname);
        if (unit >= 0) {
            GLint loc = gl::GetUniformLocation(prog, uname);
            if (loc >= 0) gl::Uniform1i(loc, unit);
        }
    }
    gl::UseProgram(0);
    return prog;
}

GLuint makeTex2D(int w, int h, GLenum internalFmt) {
    GLuint t = 0; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    gl::TexStorage2D(GL_TEXTURE_2D, 1, internalFmt, std::max(w, 1), std::max(h, 1));
    glBindTexture(GL_TEXTURE_2D, 0);
    return t;
}

GLuint makeTex2DMS(int w, int h, GLenum internalFmt, int samples) {
    GLuint t = 0; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, t);
    gl::TexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, samples, internalFmt, std::max(w, 1), std::max(h, 1), GL_TRUE);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    return t;
}

GLuint makeFboColor(GLuint colorTex, GLuint depthTex = 0, bool msaa = false) {
    GLuint fbo = 0; gl::GenFramebuffers(1, &fbo); gl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
    GLenum tgt = msaa ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
    if (colorTex) gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, tgt, colorTex, 0);
    if (depthTex) gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tgt, depthTex, 0);
    if (!colorTex) { glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return fbo;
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
    GLuint progShadow = 0, progDepthPre = 0, progDepthClip = 0, progSky = 0, progMesh = 0, progSnow = 0, progPart = 0;
    GLuint progPrefilter = 0, progDown = 0, progUp = 0, progDof = 0, progComposite = 0, progBlend = 0;

    GLuint vaoEmpty = 0, vaoMesh = 0, vaoPart = 0;
    GLuint uboScene = 0, uboPost = 0, ssboBones = 0, vboInst = 0, vboPart = 0;
    size_t instCap = 0, boneCap = 0, partCap = 0;

    GLuint cmpSampler = 0, linSampler = 0, wrapSampler = 0;
    GLuint dummy2D = 0, dummy2DArray = 0;

    GLuint shadowTex = 0, shadowFrozenTex = 0, shadowFbo[2] = {0, 0};
    GLuint hdrMS = 0, depthMS = 0, fboMainMS = 0, hdr = 0, fboHdr = 0;
    GLuint reflTex = 0, reflFrozenTex = 0, reflDepth = 0, fboRefl = 0;
    GLuint ldrTex[2] = {0, 0}, fboLdr[2] = {0, 0};
    GLuint blendTex = 0, fboBlend = 0, wipeTex = 0, fboWipe = 0;
    GLuint dofTex = 0, fboDof = 0;
    GLuint bloomTex[6] = {}, fboBloom[6] = {};
    int bloomW[6] = {}, bloomH[6] = {};

    M4 frozenSvp[2];
    bool hasFrozenShadow = false, hasFrozenRefl = false;

    void destroyTargets() {
        auto delTex = [](GLuint& t) { if (t) { glDeleteTextures(1, &t); t = 0; } };
        auto delFbo = [](GLuint& f) { if (f) { gl::DeleteFramebuffers(1, &f); f = 0; } };
        delFbo(fboMainMS); delFbo(fboHdr); delFbo(fboRefl); delFbo(fboBlend); delFbo(fboWipe); delFbo(fboDof);
        for (int i = 0; i < 2; i++) { delFbo(fboLdr[i]); delTex(ldrTex[i]); }
        for (int i = 0; i < 6; i++) { delFbo(fboBloom[i]); delTex(bloomTex[i]); }
        delTex(hdrMS); delTex(depthMS); delTex(hdr);
        delTex(reflTex); delTex(reflFrozenTex); delTex(reflDepth);
        delTex(blendTex); delTex(wipeTex); delTex(dofTex);
    }

    void ensureInst(size_t n) {
        if (n <= instCap && vboInst) return;
        instCap = std::max<size_t>(n * 3 / 2, 1024);
        if (!vboInst) gl::GenBuffers(1, &vboInst);
        gl::BindBuffer(GL_ARRAY_BUFFER, vboInst);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(instCap * sizeof(GpuInstance)), nullptr, GL_DYNAMIC_DRAW);
    }
    void ensureBones(size_t n) {
        if (n <= boneCap && ssboBones) return;
        boneCap = std::max<size_t>(n * 3 / 2, 4096);
        if (!ssboBones) gl::GenBuffers(1, &ssboBones);
        gl::BindBuffer(GL_SHADER_STORAGE_BUFFER, ssboBones);
        gl::BufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(boneCap * 48), nullptr, GL_DYNAMIC_DRAW);
    }
    void ensurePart(size_t n) {
        if (n <= partCap && vboPart) return;
        partCap = std::max<size_t>(n * 2, 256);
        if (!vboPart) gl::GenBuffers(1, &vboPart);
        gl::BindBuffer(GL_ARRAY_BUFFER, vboPart);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(partCap * sizeof(GpuParticle)), nullptr, GL_DYNAMIC_DRAW);
    }
};

void Renderer::init(Gpu& g, int width, int height, int msaa) {
    gpu = &g;
    impl = new Impl();
    GLint maxSamples = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    samples = std::min(msaa, int(maxSamples));

    // Match Direct3D 11 & Metal coordinate spaces for all offscreen FBOs:
    // GL_UPPER_LEFT maps y_ndc=+1 (HLSL top) to FBO row 0 (texcoord v=0, glReadPixels row 0),
    // and GL_ZERO_TO_ONE matches D3D11/Metal [0,1] reversed-Z depth!
    gl::ClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
    glFrontFace(GL_CW);
    glDisable(GL_CULL_FACE);
    glEnable(GL_CLIP_DISTANCE0);

    impl->progShadow    = linkProgram("VS_Shadow", "");
    impl->progDepthPre  = linkProgram("VS_Mesh",   "");
    impl->progDepthClip = linkProgram("VS_Mesh",   "PS_DepthClip");
    impl->progSky       = linkProgram("VS_Sky",    "PS_Sky");
    impl->progMesh      = linkProgram("VS_Mesh",   "PS_Mesh");
    impl->progSnow      = linkProgram("VS_Snow",   "PS_Snow");
    impl->progPart      = linkProgram("VS_Part",   "PS_Part");
    impl->progPrefilter = linkProgram("VS_Full",   "PS_Prefilter");
    impl->progDown      = linkProgram("VS_Full",   "PS_Down");
    impl->progUp        = linkProgram("VS_Full",   "PS_Up");
    impl->progDof       = linkProgram("VS_Full",   "PS_Dof");
    impl->progComposite = linkProgram("VS_Full",   "PS_Composite");
    impl->progBlend     = linkProgram("VS_Full",   "PS_Blend");

    gl::GenVertexArrays(1, &impl->vaoEmpty);
    gl::GenVertexArrays(1, &impl->vaoMesh);
    gl::GenVertexArrays(1, &impl->vaoPart);

    gl::GenBuffers(1, &impl->uboScene);
    gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboScene);
    gl::BufferData(GL_UNIFORM_BUFFER, sizeof(SceneCB), nullptr, GL_DYNAMIC_DRAW);

    gl::GenBuffers(1, &impl->uboPost);
    gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboPost);
    gl::BufferData(GL_UNIFORM_BUFFER, sizeof(PostCB), nullptr, GL_DYNAMIC_DRAW);

    impl->ensureInst(1024);
    impl->ensureBones(4096);
    impl->ensurePart(256);

    // Samplers
    gl::GenSamplers(1, &impl->cmpSampler);
    gl::SamplerParameteri(impl->cmpSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::SamplerParameteri(impl->cmpSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::SamplerParameteri(impl->cmpSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    gl::SamplerParameteri(impl->cmpSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float white[4] = {1, 1, 1, 1};
    gl::SamplerParameterfv(impl->cmpSampler, GL_TEXTURE_BORDER_COLOR, white);
    gl::SamplerParameteri(impl->cmpSampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    gl::SamplerParameteri(impl->cmpSampler, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    gl::GenSamplers(1, &impl->linSampler);
    gl::SamplerParameteri(impl->linSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::SamplerParameteri(impl->linSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::SamplerParameteri(impl->linSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::SamplerParameteri(impl->linSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    gl::GenSamplers(1, &impl->wrapSampler);
    gl::SamplerParameteri(impl->wrapSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::SamplerParameteri(impl->wrapSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::SamplerParameteri(impl->wrapSampler, GL_TEXTURE_WRAP_S, GL_REPEAT);
    gl::SamplerParameteri(impl->wrapSampler, GL_TEXTURE_WRAP_T, GL_REPEAT);
    gl::SamplerParameterf(impl->wrapSampler, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8.f);

    // Dummy 1x1 textures
    uint8_t zero[4] = {0, 0, 0, 0};
    impl->dummy2D = makeTex2D(1, 1, GL_RGBA8);
    glBindTexture(GL_TEXTURE_2D, impl->dummy2D);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, zero);
    glGenTextures(1, &impl->dummy2DArray);
    glBindTexture(GL_TEXTURE_2D_ARRAY, impl->dummy2DArray);
    gl::TexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, 1, 1, 1);
    gl::TexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, zero);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    // Shadow cascades: 2-layer 2048^2 depth array
    glGenTextures(1, &impl->shadowTex);
    glBindTexture(GL_TEXTURE_2D_ARRAY, impl->shadowTex);
    gl::TexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT32F, 2048, 2048, 2);
    glGenTextures(1, &impl->shadowFrozenTex);
    glBindTexture(GL_TEXTURE_2D_ARRAY, impl->shadowFrozenTex);
    gl::TexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT32F, 2048, 2048, 2);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    for (int k = 0; k < 2; k++) {
        gl::GenFramebuffers(1, &impl->shadowFbo[k]);
        gl::BindFramebuffer(GL_FRAMEBUFFER, impl->shadowFbo[k]);
        gl::FramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, impl->shadowTex, 0, k);
        glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
    }
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);

    matTex.load(g);
    textures = std::getenv("WP_NO_TEXTURES") == nullptr;
    resize(width, height);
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
    samples = q == Quality::Low ? 1 : 4;
    if (W > 0 && H > 0) createTargets();
}

void Renderer::createTargets() {
    impl->destroyTargets();
    impl->hasFrozenShadow = false;
    impl->hasFrozenRefl = false;

    if (samples > 1) {
        impl->hdrMS = makeTex2DMS(W, H, GL_RGBA16F, samples);
        impl->depthMS = makeTex2DMS(W, H, GL_DEPTH_COMPONENT32F, samples);
        impl->fboMainMS = makeFboColor(impl->hdrMS, impl->depthMS, true);
    } else {
        impl->depthMS = makeTex2D(W, H, GL_DEPTH_COMPONENT32F);
    }
    impl->hdr = makeTex2D(W, H, GL_RGBA16F);
    impl->fboHdr = makeFboColor(impl->hdr, samples > 1 ? 0 : impl->depthMS, false);

    impl->reflTex = makeTex2D(W / 2, H / 2, GL_RGBA16F);
    impl->reflFrozenTex = makeTex2D(W / 2, H / 2, GL_RGBA16F);
    impl->reflDepth = makeTex2D(W / 2, H / 2, GL_DEPTH_COMPONENT32F);
    impl->fboRefl = makeFboColor(impl->reflTex, impl->reflDepth, false);

    for (int i = 0; i < 2; i++) {
        impl->ldrTex[i] = makeTex2D(W, H, GL_RGBA8);
        impl->fboLdr[i] = makeFboColor(impl->ldrTex[i]);
    }
    impl->blendTex = makeTex2D(W, H, GL_RGBA8);
    impl->fboBlend = makeFboColor(impl->blendTex);
    impl->wipeTex = makeTex2D(W, H, GL_RGBA8);
    impl->fboWipe = makeFboColor(impl->wipeTex);
    impl->dofTex = makeTex2D(W / 2, H / 2, GL_RGBA16F);
    impl->fboDof = makeFboColor(impl->dofTex);
    int bw = W / 2, bh = H / 2;
    for (int i = 0; i < 6; i++) {
        impl->bloomW[i] = std::max(bw, 1); impl->bloomH[i] = std::max(bh, 1);
        impl->bloomTex[i] = makeTex2D(impl->bloomW[i], impl->bloomH[i], GL_RGBA16F);
        impl->fboBloom[i] = makeFboColor(impl->bloomTex[i]);
        bw /= 2; bh /= 2;
    }
}

namespace {
void bindMeshVAO(GLuint vao, GLuint vb, GLuint ib, GLuint instVB) {
    gl::BindVertexArray(vao);
    gl::BindBuffer(GL_ARRAY_BUFFER, vb);
    gl::EnableVertexAttribArray(0); gl::VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);  gl::VertexAttribDivisor(0, 0);
    gl::EnableVertexAttribArray(1); gl::VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)12); gl::VertexAttribDivisor(1, 0);
    gl::EnableVertexAttribArray(2); gl::VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)24); gl::VertexAttribDivisor(2, 0);
    gl::EnableVertexAttribArray(3); gl::VertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, sizeof(Vertex), (void*)28); gl::VertexAttribDivisor(3, 0);
    gl::EnableVertexAttribArray(4); gl::VertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)32); gl::VertexAttribDivisor(4, 0);
    gl::BindBuffer(GL_ARRAY_BUFFER, instVB);
    for (int k = 0; k < 5; k++) {
        gl::EnableVertexAttribArray(GLuint(5 + k));
        gl::VertexAttribPointer(GLuint(5 + k), 4, GL_FLOAT, GL_FALSE, sizeof(GpuInstance), (void*)(uintptr_t(k * 16)));
        gl::VertexAttribDivisor(GLuint(5 + k), 1);
    }
    gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
}
} // namespace

void Renderer::render(const FrameDesc& f, int slot, uint32_t frameIndex, RenderReuse reuse) {
    std::vector<int> order(f.draws.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const DrawItem &x = f.draws[size_t(a)], &y = f.draws[size_t(b)];
        bool dx = x.inst.alpha < .999f, dy = y.inst.alpha < .999f;
        return dx != dy ? dy : x.mesh < y.mesh;
    });
    impl->ensureInst(order.size() + 1);
    if (!order.empty()) {
        std::vector<GpuInstance> inst(order.size());
        for (size_t k = 0; k < order.size(); k++) {
            const auto& d = f.draws[size_t(order[k])].inst; auto& g = inst[k];
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) g.r[r][q] = d.world.m[r][q];
            g.tint[0] = d.tint.x; g.tint[1] = d.tint.y; g.tint[2] = d.tint.z; g.tint[3] = d.alpha;
            g.mat[0] = float(d.material); g.mat[1] = float(d.boneOffset); g.mat[2] = d.emissive; g.mat[3] = d.variation;
        }
        gl::BindBuffer(GL_ARRAY_BUFFER, impl->vboInst);
        gl::BufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(inst.size() * sizeof(GpuInstance)), inst.data());
    }
    impl->ensureBones(f.bones.size() + 1);
    if (!f.bones.empty()) {
        std::vector<float> rows(f.bones.size() * 12);
        for (size_t b = 0; b < f.bones.size(); b++)
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) rows[b * 12 + r * 4 + q] = f.bones[b].m[r][q];
        gl::BindBuffer(GL_SHADER_STORAGE_BUFFER, impl->ssboBones);
        gl::BufferSubData(GL_SHADER_STORAGE_BUFFER, 0, GLsizeiptr(rows.size() * 4), rows.data());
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

    GLuint bdTex = f.backdrop.id > 0 ? texId(backdropTexture(*gpu, f.backdrop.id)) : 0;
    GLuint bdAnim = f.backdrop.id > 0 ? texId(backdropAnimTexture(*gpu, f.backdrop.id)) : 0;
    GLuint trTex = texId(treeCardsTexture(*gpu));
    GLuint sgTex = texId(signCardsTexture(*gpu));

    auto uploadSceneCB = [&](const M4& viewProj, V3 cam, bool reflectPass) {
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
        cb.backdropA[0] = bd.x0; cb.backdropA[1] = bd.y0; cb.backdropA[2] = bd.scale; cb.backdropA[3] = bdTex ? 1.f : 0.f;
        put4(cb.backdropB, bd.tint * (bd.exposure / std::max(f.post.exposure, 1e-3f)), bd.sun);
        cb.backdropC[0] = bd.focal > 0 ? bd.focal : f.lens.focal; cb.backdropC[1] = bd.focal > 0 ? bd.horizon : f.lens.horizon;
        cb.backdropC[2] = bd.saturation; cb.backdropC[3] = 1.f / float(shadowSize);
        gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboScene);
        gl::BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(cb), &cb);
    };

    auto bindSceneTextures = [&](bool reflectPass) {
        auto bindT = [](int unit, GLenum target, GLuint tex, GLuint samp) {
            gl::ActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(target, tex);
            gl::BindSampler(GLuint(unit), samp);
        };
        bindT(2, GL_TEXTURE_2D_ARRAY, useFrozenShadow ? impl->shadowFrozenTex : impl->shadowTex, impl->cmpSampler);
        bindT(3, GL_TEXTURE_2D, reflectPass ? impl->dummy2D : (useFrozenRefl ? impl->reflFrozenTex : impl->reflTex), impl->linSampler);
        bindT(4, GL_TEXTURE_2D_ARRAY, matTex.albedo ? texId(matTex.albedo) : impl->dummy2DArray, impl->wrapSampler);
        bindT(5, GL_TEXTURE_2D_ARRAY, matTex.surface ? texId(matTex.surface) : impl->dummy2DArray, impl->wrapSampler);
        bindT(6, GL_TEXTURE_2D, bdTex ? bdTex : impl->dummy2D, impl->linSampler);
        bindT(7, GL_TEXTURE_2D_ARRAY, trTex ? trTex : impl->dummy2DArray, impl->wrapSampler);
        bindT(8, GL_TEXTURE_2D, bdAnim ? bdAnim : impl->dummy2D, impl->linSampler);
        bindT(9, GL_TEXTURE_2D_ARRAY, sgTex ? sgTex : impl->dummy2DArray, impl->wrapSampler);
    };

    auto drawMeshes = [&](bool depthOnly, const std::vector<char>* vis) {
        auto shown = [&](size_t i) { return !vis || (*vis)[i]; };
        size_t k = 0;
        while (k < order.size()) {
            if (!shown(k)) { k++; continue; }
            const DrawItem& d0 = f.draws[size_t(order[k])]; const GpuMesh* m = d0.mesh;
            bool dither = d0.inst.alpha < .999f; size_t start = k;
            while (k < order.size() && shown(k) && f.draws[size_t(order[k])].mesh == m && (f.draws[size_t(order[k])].inst.alpha < .999f) == dither) k++;
            gl::UseProgram(depthOnly ? ((dither || m->cutout) ? impl->progDepthClip : impl->progDepthPre) : impl->progMesh);
            GLuint vb = 0, ib = 0;
            ensureGLMeshUploaded(m, vb, ib);
            bindMeshVAO(impl->vaoMesh, vb, ib, impl->vboInst);
            gl::DrawElementsInstancedBaseInstance(GL_TRIANGLES, GLsizei(m->count), GL_UNSIGNED_INT, nullptr, GLsizei(k - start), GLuint(start));
        }
    };

    gl::BindBufferBase(GL_UNIFORM_BUFFER, 0, impl->uboScene);
    gl::BindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, impl->ssboBones);
    glDisable(GL_BLEND);

    // ---- 1. Shadow cascades
    std::vector<char> visMask;
    if (!useFrozenShadow) {
        glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.0f, 800.0f);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glViewport(0, 0, 2048, 2048);
        gl::UseProgram(impl->progShadow);
        for (int cIdx = 0; cIdx < 2; cIdx++) {
            cullMask(svp[cIdx], visMask);
            std::vector<int> casters; casters.reserve(order.size());
            for (size_t q = 0; q < order.size(); q++) if (visMask[q] && f.draws[size_t(order[q])].shadow) casters.push_back(int(q));
            gl::BindFramebuffer(GL_FRAMEBUFFER, impl->shadowFbo[cIdx]);
            glClearDepth(1.0); glClear(GL_DEPTH_BUFFER_BIT);
            uploadSceneCB(svp[cIdx], eye, false);
            size_t j = 0;
            while (j < casters.size()) {
                size_t s = j; const GpuMesh* m = f.draws[size_t(order[size_t(casters[j])])].mesh;
                while (j < casters.size() && casters[j] == casters[s] + int(j - s) && f.draws[size_t(order[size_t(casters[j])])].mesh == m) j++;
                GLuint vb = 0, ib = 0; ensureGLMeshUploaded(m, vb, ib);
                bindMeshVAO(impl->vaoMesh, vb, ib, impl->vboInst);
                gl::DrawElementsInstancedBaseInstance(GL_TRIANGLES, GLsizei(m->count), GL_UNSIGNED_INT, nullptr, GLsizei(j - s), GLuint(casters[s]));
            }
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        if (captureShadow) {
            gl::CopyImageSubData(impl->shadowTex, GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0,
                                 impl->shadowFrozenTex, GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, 2048, 2048, 2);
            impl->frozenSvp[0] = svp[0]; impl->frozenSvp[1] = svp[1]; impl->hasFrozenShadow = true;
        }
    }

    auto drawSkyAndScene = [&](bool reflectPass, const std::vector<char>* vis) {
        bindSceneTextures(reflectPass);
        // Sky
        glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND);
        gl::UseProgram(impl->progSky);
        gl::BindVertexArray(impl->vaoEmpty);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        // Depth pre-pass (reversed-Z: GreaterEqual, clear=0)
        glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_GEQUAL);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        drawMeshes(true, vis);
        // Shaded meshes
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_FALSE);
        drawMeshes(false, vis);
    };

    // ---- 2. Optional planar reflection
    if (f.reflections && !useFrozenRefl) {
        M4 R; R.m[1][1] = -1; R.m[1][3] = 2 * f.waterLevel;
        V3 reye{eye.x, 2 * f.waterLevel - eye.y, eye.z};
        gl::BindFramebuffer(GL_FRAMEBUFFER, impl->fboRefl);
        glViewport(0, 0, W / 2, H / 2);
        glClearColor(0, 0, 0, 0); glClearDepth(0.0); glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        uploadSceneCB(vp * R, reye, true);
        cullMask(vp * R, visMask);
        drawSkyAndScene(true, &visMask);
        if (captureRefl) {
            gl::CopyImageSubData(impl->reflTex, GL_TEXTURE_2D, 0, 0, 0, 0,
                                 impl->reflFrozenTex, GL_TEXTURE_2D, 0, 0, 0, 0, W / 2, H / 2, 1);
            impl->hasFrozenRefl = true;
        }
    } else if (captureRefl && !f.reflections) {
        impl->hasFrozenRefl = false;
    }

    // ---- 3. Main HDR pass
    gl::BindFramebuffer(GL_FRAMEBUFFER, samples > 1 ? impl->fboMainMS : impl->fboHdr);
    glViewport(0, 0, W, H);
    glClearColor(0, 0, 0, 0); glClearDepth(0.0); glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    uploadSceneCB(vp, eye, false);
    cullMask(vp, visMask);
    drawSkyAndScene(false, &visMask);

    // Snowfall & sorted particles (premultiplied blend, depth read)
    glEnable(GL_BLEND);
    gl::BlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    gl::BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDepthFunc(GL_GEQUAL);
    if (f.snowfall > 0.01f) {
        gl::UseProgram(impl->progSnow);
        gl::BindVertexArray(impl->vaoEmpty);
        gl::DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(9000 * std::min(f.snowfall, 1.f)));
    }
    if (!f.particles.empty()) {
        std::vector<int> po(f.particles.size()); for (size_t i = 0; i < po.size(); i++) po[i] = int(i);
        std::sort(po.begin(), po.end(), [&](int a, int b) { return f.particles[size_t(a)].pos.z < f.particles[size_t(b)].pos.z; });
        std::vector<GpuParticle> ps(po.size());
        for (size_t i = 0; i < po.size(); i++) {
            const auto& p = f.particles[size_t(po[i])]; auto& g = ps[i];
            put4(g.posSize, p.pos, p.size); put4(g.col, p.color, p.alpha); g.kind[0] = float(p.kind);
        }
        impl->ensurePart(ps.size());
        gl::BindBuffer(GL_ARRAY_BUFFER, impl->vboPart);
        gl::BufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(ps.size() * sizeof(GpuParticle)), ps.data());
        gl::BindVertexArray(impl->vaoPart);
        for (int k = 0; k < 3; k++) {
            gl::EnableVertexAttribArray(GLuint(k));
            gl::VertexAttribPointer(GLuint(k), 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle), (void*)(uintptr_t(k * 16)));
            gl::VertexAttribDivisor(GLuint(k), 1);
        }
        gl::UseProgram(impl->progPart);
        gl::DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(ps.size()));
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    // MSAA resolve into impl->hdr
    if (samples > 1) {
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, impl->fboMainMS);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, impl->fboHdr);
        gl::BlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }

    // ---- 4. Post-processing (Bloom -> DoF -> ACES Composite -> ldr[slot])
    PostCB pc{};
    const auto& P = f.post;
    pc.grade0[0] = P.exposure; pc.grade0[1] = P.bloom; pc.grade0[2] = P.vignette; pc.grade0[3] = P.grain;
    pc.grade1[0] = P.saturation; pc.grade1[1] = P.contrast; pc.grade1[2] = float(int(f.style)); pc.grade1[3] = wrapShaderTime(f.time);
    put4(pc.lift, P.lift, P.focusDist); put4(pc.gain, P.gain, P.focusRange);
    pc.dof[0] = P.dofAmount * (W / 1280.f); pc.dof[1] = P.tiltShift; pc.dof[2] = P.weave; pc.dof[3] = 0;
    pc.frame[0] = float(frameIndex % 65536u);

    gl::BindBufferBase(GL_UNIFORM_BUFFER, 0, impl->uboPost);
    glDisable(GL_DEPTH_TEST);
    gl::BindVertexArray(impl->vaoEmpty);

    auto runPost = [&](GLuint prog, GLuint dstFbo, int dw, int dh, GLuint s0, int sw, int sh, GLuint s1, GLuint s2, bool additive) {
        pc.texel[0] = 1.f / float(sw); pc.texel[1] = 1.f / float(sh); pc.texel[2] = float(sw); pc.texel[3] = float(sh);
        gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboPost);
        gl::BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(pc), &pc);
        gl::BindFramebuffer(GL_FRAMEBUFFER, dstFbo);
        glViewport(0, 0, dw, dh);
        if (additive) {
            glEnable(GL_BLEND);
            gl::BlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
            gl::BlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
        } else {
            glDisable(GL_BLEND);
        }
        auto bindP = [&](int unit, GLuint tex) {
            gl::ActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, tex ? tex : impl->dummy2D);
            gl::BindSampler(GLuint(unit), impl->linSampler);
        };
        bindP(1, s0); bindP(2, s1); bindP(3, s2);
        gl::UseProgram(prog);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    };

    runPost(impl->progPrefilter, impl->fboBloom[0], impl->bloomW[0], impl->bloomH[0], impl->hdr, W, H, 0, 0, false);
    for (int k = 1; k < 6; k++)
        runPost(impl->progDown, impl->fboBloom[k], impl->bloomW[k], impl->bloomH[k], impl->bloomTex[k - 1], impl->bloomW[k - 1], impl->bloomH[k - 1], 0, 0, false);
    for (int k = 5; k > 0; k--)
        runPost(impl->progUp, impl->fboBloom[k - 1], impl->bloomW[k - 1], impl->bloomH[k - 1], impl->bloomTex[k], impl->bloomW[k], impl->bloomH[k], 0, 0, true);
    if (P.dofAmount > 0)
        runPost(impl->progDof, impl->fboDof, W / 2, H / 2, impl->hdr, W, H, 0, 0, false);
    runPost(impl->progComposite, impl->fboLdr[slot], W, H, impl->hdr, W, H, impl->bloomTex[0], impl->dofTex, false);
    glDisable(GL_BLEND);
}

void Renderer::renderWipe(const FrameDesc& f, uint32_t frameIndex) {
    if (f.draws.empty()) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, impl->fboWipe);
        glViewport(0, 0, W, H); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    std::vector<int> order(f.draws.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const DrawItem &x = f.draws[size_t(a)], &y = f.draws[size_t(b)];
        bool dx = x.inst.alpha < .999f, dy = y.inst.alpha < .999f;
        return dx != dy ? dy : x.mesh < y.mesh;
    });
    impl->ensureInst(order.size() + 1);
    {
        std::vector<GpuInstance> inst(order.size());
        for (size_t k = 0; k < order.size(); k++) {
            const auto& d = f.draws[size_t(order[k])].inst; auto& g = inst[k];
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) g.r[r][q] = d.world.m[r][q];
            g.tint[0] = d.tint.x; g.tint[1] = d.tint.y; g.tint[2] = d.tint.z; g.tint[3] = d.alpha;
            g.mat[0] = float(d.material); g.mat[1] = float(d.boneOffset); g.mat[2] = d.emissive; g.mat[3] = d.variation;
        }
        gl::BindBuffer(GL_ARRAY_BUFFER, impl->vboInst);
        gl::BufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(inst.size() * sizeof(GpuInstance)), inst.data());
    }
    impl->ensureBones(f.bones.size() + 1);
    if (!f.bones.empty()) {
        std::vector<float> rows(f.bones.size() * 12);
        for (size_t b = 0; b < f.bones.size(); b++)
            for (int r = 0; r < 3; r++) for (int q = 0; q < 4; q++) rows[b * 12 + r * 4 + q] = f.bones[b].m[r][q];
        gl::BindBuffer(GL_SHADER_STORAGE_BUFFER, impl->ssboBones);
        gl::BufferSubData(GL_SHADER_STORAGE_BUFFER, 0, GLsizeiptr(rows.size() * 4), rows.data());
    }

    const float nearZ = 0.08f;
    M4 view = lensView(f.lens), proj = lensProjection(f.lens, nearZ), vp = proj * view;
    V3 eye = f.lens.pos + V3{0, f.lens.eye, 0};
    V3 L = normalize(f.sunDir);
    M4 lv = M4::lookAt(f.shadowFocus + L * (f.shadowRadius * 3), f.shadowFocus, std::fabs(L.y) > .95f ? V3{0, 0, 1} : V3{0, 1, 0});
    M4 svp0 = M4::ortho(-f.shadowRadius, f.shadowRadius, -f.shadowRadius, f.shadowRadius, 0.1f, f.shadowRadius * 6) * lv;

    auto uploadCB = [&](const M4& viewProj, V3 cam, bool shadowsOn) {
        SceneCB cb{};
        put(cb.viewProj, viewProj); put(cb.invViewProj, inverse4(viewProj)); put(cb.shadowVP[0], svp0); put(cb.shadowVP[1], svp0);
        put4(cb.camPos, cam, float(f.time)); put4(cb.sunDir, L, float(int(f.style)));
        put4(cb.sunColor, f.sunColor, f.flicker); put4(cb.skyAmb, f.skyAmbient, f.stepTime);
        put4(cb.groundAmb, f.groundAmbient, 0); put4(cb.rimColor, f.rimColor, 0); put4(cb.fogColor, f.fog.color, 0);
        cb.fogParams[1] = 1000;
        cb.screen[0] = float(W); cb.screen[1] = float(H); cb.screen[2] = 1.f / W; cb.screen[3] = 1.f / H;
        cb.lensP[0] = f.lens.focal; cb.lensP[1] = f.lens.horizon; cb.lensP[2] = f.lens.eye;
        size_t nl = std::min<size_t>(f.lights.size(), size_t(kMaxLights));
        for (size_t i = 0; i < nl; i++) { put4(cb.lightPos[i], f.lights[i].pos, f.lights[i].radius); put4(cb.lightCol[i], f.lights[i].color, f.lights[i].flicker); }
        cb.counts[0] = float(nl); cb.counts[1] = 1.f; cb.counts[2] = shadowsOn ? 1.f : 0.f; cb.counts[3] = textures && matTex.loaded > 0 ? 1.f : 0.f;
        gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboScene);
        gl::BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(cb), &cb);
    };

    gl::BindBufferBase(GL_UNIFORM_BUFFER, 0, impl->uboScene);
    gl::BindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, impl->ssboBones);
    glDisable(GL_BLEND);

    // Shadow slice 0
    gl::BindFramebuffer(GL_FRAMEBUFFER, impl->shadowFbo[0]);
    glViewport(0, 0, 2048, 2048); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.0f, 800.0f); glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glClearDepth(1.0); glClear(GL_DEPTH_BUFFER_BIT);
    uploadCB(svp0, eye, false);
    gl::UseProgram(impl->progShadow);
    for (size_t k = 0; k < order.size(); ) {
        size_t s0 = k; const GpuMesh* m = f.draws[size_t(order[k])].mesh;
        while (k < order.size() && f.draws[size_t(order[k])].mesh == m) k++;
        GLuint vb = 0, ib = 0; ensureGLMeshUploaded(m, vb, ib);
        bindMeshVAO(impl->vaoMesh, vb, ib, impl->vboInst);
        gl::DrawElementsInstancedBaseInstance(GL_TRIANGLES, GLsizei(m->count), GL_UNSIGNED_INT, nullptr, GLsizei(k - s0), GLuint(s0));
    }
    glDisable(GL_POLYGON_OFFSET_FILL); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    // Main wipe pass into hdrMS -> hdr
    gl::BindFramebuffer(GL_FRAMEBUFFER, samples > 1 ? impl->fboMainMS : impl->fboHdr);
    glViewport(0, 0, W, H); glClearColor(0, 0, 0, 0); glClearDepth(0.0); glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    uploadCB(vp, eye, true);
    auto bindT = [](int unit, GLenum target, GLuint tex, GLuint samp) {
        gl::ActiveTexture(GL_TEXTURE0 + unit); glBindTexture(target, tex); gl::BindSampler(GLuint(unit), samp);
    };
    bindT(2, GL_TEXTURE_2D_ARRAY, impl->shadowTex, impl->cmpSampler);
    bindT(3, GL_TEXTURE_2D, impl->dummy2D, impl->linSampler);
    bindT(4, GL_TEXTURE_2D_ARRAY, matTex.albedo ? texId(matTex.albedo) : impl->dummy2DArray, impl->wrapSampler);
    bindT(5, GL_TEXTURE_2D_ARRAY, matTex.surface ? texId(matTex.surface) : impl->dummy2DArray, impl->wrapSampler);
    bindT(6, GL_TEXTURE_2D, impl->dummy2D, impl->linSampler);
    bindT(7, GL_TEXTURE_2D_ARRAY, impl->dummy2DArray, impl->wrapSampler);
    bindT(8, GL_TEXTURE_2D, impl->dummy2D, impl->linSampler);
    bindT(9, GL_TEXTURE_2D_ARRAY, impl->dummy2DArray, impl->wrapSampler);

    auto drawAll = [&](bool depthOnly) {
        for (size_t k = 0; k < order.size(); ) {
            const DrawItem& d0 = f.draws[size_t(order[k])]; const GpuMesh* m = d0.mesh; bool dither = d0.inst.alpha < .999f; size_t s0 = k;
            while (k < order.size() && f.draws[size_t(order[k])].mesh == m && (f.draws[size_t(order[k])].inst.alpha < .999f) == dither) k++;
            gl::UseProgram(depthOnly ? ((dither || m->cutout) ? impl->progDepthClip : impl->progDepthPre) : impl->progMesh);
            GLuint vb = 0, ib = 0; ensureGLMeshUploaded(m, vb, ib);
            bindMeshVAO(impl->vaoMesh, vb, ib, impl->vboInst);
            gl::DrawElementsInstancedBaseInstance(GL_TRIANGLES, GLsizei(m->count), GL_UNSIGNED_INT, nullptr, GLsizei(k - s0), GLuint(s0));
        }
    };
    glDepthFunc(GL_GEQUAL);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); glDepthMask(GL_TRUE); drawAll(true);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthMask(GL_FALSE); drawAll(false);
    if (samples > 1) {
        gl::BindFramebuffer(GL_READ_FRAMEBUFFER, impl->fboMainMS);
        gl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, impl->fboHdr);
        gl::BlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }

    // Composite into wipeTex
    PostCB pc{};
    pc.texel[0] = 1.f / W; pc.texel[1] = 1.f / H; pc.texel[2] = float(W); pc.texel[3] = float(H);
    const auto& P = f.post;
    pc.grade0[0] = P.exposure; pc.grade0[3] = P.grain;
    pc.grade1[0] = P.saturation; pc.grade1[1] = P.contrast; pc.grade1[2] = float(int(f.style)); pc.grade1[3] = wrapShaderTime(f.time);
    put4(pc.lift, P.lift, P.focusDist); put4(pc.gain, P.gain, P.focusRange);
    pc.frame[0] = float(frameIndex % 65536u); pc.frame[1] = 1.f;
    gl::BindBufferBase(GL_UNIFORM_BUFFER, 0, impl->uboPost);
    gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboPost);
    gl::BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(pc), &pc);
    gl::BindFramebuffer(GL_FRAMEBUFFER, impl->fboWipe);
    glViewport(0, 0, W, H); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    bindT(1, GL_TEXTURE_2D, impl->hdr, impl->linSampler);
    bindT(2, GL_TEXTURE_2D, impl->dummy2D, impl->linSampler);
    bindT(3, GL_TEXTURE_2D, impl->dummy2D, impl->linSampler);
    gl::UseProgram(impl->progComposite);
    gl::BindVertexArray(impl->vaoEmpty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::present(GpuTextureHandle dstTex, void* /*drawable*/, int vx, int vy, int vw, int vh, const TransitionParams& tr) {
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

    gl::BindBufferBase(GL_UNIFORM_BUFFER, 0, impl->uboPost);
    gl::BindBuffer(GL_UNIFORM_BUFFER, impl->uboPost);
    gl::BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(pc), &pc);

    GLuint targetFbo = dstTex ? GLuint(uintptr_t(dstTex)) : 0u;
    gl::BindFramebuffer(GL_FRAMEBUFFER, targetFbo);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    if (targetFbo == 0) {
        // On-screen default framebuffer has window row 0 at bottom, so GL_LOWER_LEFT puts uv=(0,0) at top of screen!
        gl::ClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glViewport(vx, vy, vw, vh);
    auto bindP = [&](int unit, GLuint tex) {
        gl::ActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, tex ? tex : impl->dummy2D);
        gl::BindSampler(GLuint(unit), impl->linSampler);
    };
    bindP(1, impl->ldrTex[0]);
    bindP(2, impl->ldrTex[1]);
    bindP(3, tr.hasWipe ? impl->wipeTex : impl->dummy2D);
    gl::UseProgram(impl->progBlend);
    gl::BindVertexArray(impl->vaoEmpty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if (targetFbo == 0) gl::ClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
}

void Renderer::presentOffscreen(const TransitionParams& tr) {
    present(reinterpret_cast<GpuTextureHandle>(uintptr_t(impl->fboBlend)), nullptr, 0, 0, W, H, tr);
}

void Renderer::readbackTransition(const TransitionParams& tr, std::vector<uint8_t>& rgba) {
    presentOffscreen(tr);
    gl::BindFramebuffer(GL_FRAMEBUFFER, impl->fboBlend);
    rgba.resize(size_t(W) * size_t(H) * 4);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
}

void Renderer::readback(int slot, std::vector<uint8_t>& rgba) {
    gl::BindFramebuffer(GL_FRAMEBUFFER, impl->fboLdr[slot]);
    rgba.resize(size_t(W) * size_t(H) * 4);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
}

} // namespace wp
