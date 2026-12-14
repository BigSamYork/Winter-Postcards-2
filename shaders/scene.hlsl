// Winter Postcards 2 - scene shaders (meshes, shadows, sky, snowfall, particles).
// Material ids must match src/render/mesh.hpp.

cbuffer Scene : register(b0) {
    float4x4 viewProj;
    float4x4 invViewProj;
    float4x4 shadowVP[2];
    float4 camPos;      // xyz, time
    float4 sunDir;      // xyz toward light, style (0 storybook, 1 miniature)
    float4 sunColor;    // rgb, flicker
    float4 skyAmb;      // rgb, stepTime
    float4 groundAmb;   // rgb, snowfall
    float4 rimColor;    // rgb, wind
    float4 fogColor;    // rgb, density
    float4 fogParams;   // heightFalloff, startDist, waterLevel, reflectionPass(1)/mainPass(0)
    float4 screen;      // w, h, 1/w, 1/h
    float4 lensP;       // focal, horizon, eye, reflectionsAvailable
    float4 lightPos[80];   // kMaxLights (src/render/frame.hpp)
    float4 lightCol[80];
    float4 counts;      // numLights, numSnow, shadowsOn, material textures on
    float4 skyZenith;   // rgb, sunSize
    float4 skyHorizon;  // rgb, sunGlow
    float4 skyHaze;     // rgb, moon
    float4 skySunDir;   // xyz, stars
    float4 skySunCol;   // rgb, aurora
    float4 skyMoonDir;  // xyz, clouds
    float4 skyAurora;   // rgb, cloudShade
    float4 skyMisc;     // meteor, milkyWay, fluidTime, quality (0 low, 1 medium, 2 high)
    float4 skyMeteorA;  // startDir.xyz, brightness
    float4 skyMeteorB;  // endDir.xyz, tint
    float4 backdropA;   // photo backdrop (src/render/backdrop.hpp): card px of its top-left, card px per photo px, on
    float4 backdropB;   // rgb gain on the inverse-tonemapped photo, sun over it
    float4 backdropC;   // the card's lens: focal, horizon; saturation; shadowInvSize
};
#ifndef __spirv__
// The point lights whose sphere reaches this draw's bounds (src/render/renderer.cpp setDrawLights; D3D11 only):
// drawLightCount.x lights listed in drawLight[i].x, or 0xffffffff for every light. The SPIR-V builds (macOS, Linux)
// loop over every light.
cbuffer DrawLights : register(b2) {
    uint4 drawLightCount;
    uint4 drawLight[80];
};
#endif

StructuredBuffer<float4> bones : register(t0);
Texture2DArray<float> shadowMap : register(t1);
Texture2D<float4> reflectionTex : register(t2);
// Material textures (src/render/textures.hpp): albedo rgb; surface normal xy, roughness.
Texture2DArray<float4> matAlb : register(t3);
Texture2DArray<float4> matSurf : register(t4);
// The plate's photographic backdrop: colour (sRGB) and, in alpha, where it covers the procedural sky.
Texture2D<float4> backdropTex : register(t5);
// Trees cut out of photographs (M_PHOTOTREE): colour and coverage; a card's layer is its object-space z.
Texture2DArray<float4> treeTex : register(t6);
// The backdrop's moving water: r river, g falls (src/render/backdrop.hpp).
Texture2D<float4> backdropAnim : register(t7);
// Painted wooden signboards (M_SIGN, src/render/backdrop.hpp): rgb painted board/lettering, a gold-leaf mask.
Texture2DArray<float4> signTex : register(t8);
SamplerComparisonState shadowCmp : register(s0);
SamplerState linearClamp : register(s1);
SamplerState wrapAniso : register(s2);
float4 photoTreeAt(float3 op) {
    float2 uv = float2(saturate(op.x + .5), 1 - saturate(op.y));
    float4 s = treeTex.Sample(linearClamp, float3(uv, round(op.z)));
    s.a *= smoothstep(0.0, 0.015, uv.y);
    return s;
}

// Texture layers: the order of kTextureLayers in src/render/textures.cpp.
#define T_ROCK_STRATA 0
#define T_ROCK_LEDGE 1
#define T_ROCK_BOULDER 2
#define T_BARK_SCALY 3
#define T_BARK_FURROW 4
#define T_WOOD 5
#define T_WOOD_PAINT 6
#define T_SNOW 7
#define T_SNOW_DRIFT 8
#define T_ICE 9
#define T_ICE_RINK 10
#define T_CLOTH 11
#define T_FELT 12
#define T_KNIT 13
#define T_LEATHER 14
#define T_BRICK 15
#define T_ROOF 16
#define T_PLASTER 17
#define T_ASPHALT 18
#define T_SAND 19
#define T_DUNE 20
#define T_NEEDLES 21
#define T_CLAY 22
#define T_COTTON 23
#define T_WATER 24
#define T_FALLS 25
#define T_HORSE_COAT 26
#define T_REINDEER_FUR 27
#define T_SHEEP_WOOL 28
#define T_WORKSHOP_FLOOR 29
#define T_WORKSHOP_WALL 30
#define T_BENCH_WOOD 31
#define T_LIMESTONE_ASHLAR 32
#define T_RUNDLE_STONE 33
#define T_SLEIGH_LACQUER 34
#define T_GIFT_WRAP 35

static const float PI = 3.14159265;
#define STYLE (sunDir.w)
#define TIME (camPos.w)
#define FTIME (skyMisc.z)
#define QUALITY (skyMisc.w)
static int gQualityTier = 1; // compile-time specialized in PS_MeshLow (0), PS_Mesh (1), PS_MeshHigh (2) on D3D11

// Gerstner ocean swell helper (shared by VS_Mesh displacement and PS_Mesh ocean shading on water kind 3).
// Returns (disp.x, disp.y, disp.z, crest) and outputs analytic surface slope (dH/dx, dH/dz).
float4 oceanWaves(float2 xz, float t, float shoreAtten, float farAtten, float fp, out float2 slope) {
    // 5 directional swells: long primary Arctic ocean rollers + crossed secondary swells + chop.
    // (dirX, dirZ, wavelength_m, amplitude_m)
    const float4 W[5] = {
        float4( 0.14,  0.99, 26.0, 0.24),
        float4(-0.34,  0.94, 15.5, 0.15),
        float4( 0.48,  0.88,  9.2, 0.085),
        float4(-0.62,  0.78,  5.4, 0.045),
        float4( 0.22,  0.97,  3.1, 0.024)
    };
    const float TAU = 6.2831853;
    float3 disp = 0;
    slope = 0;
    float crest = 0;
    float att = shoreAtten * farAtten;
    [unroll] for (int k = 0; k < 5; k++) {
        float2 d = normalize(W[k].xy);
        float lam = W[k].z;
        float kk = TAU / lam;
        float spd = sqrt(9.81 * kk) * 0.72;
        float amp = W[k].w * att;
        float aa = fp > 0 ? saturate(lam / max(fp * 5.0, 1e-4) - 0.6) : 1.0;
        float ph = kk * dot(d, xz) - spd * t + k * 1.93;
        float s = sin(ph), c = cos(ph);
        float steep = 0.42; // Gerstner horizontal pinch (keeps crests crisp without looping)
        disp.xz += d * (-steep * amp * s);
        disp.y  += amp * c;
        float kA = kk * amp * aa;
        slope   += d * (-kA * s);
        crest   += saturate(c * 0.5 + 0.5) * (amp / max(0.05, W[k].w)) * (k >= 1 ? 0.35 : 0.45);
    }
    return float4(disp, saturate(crest));
}

// ------------------------------------------------------------------ noise
float hash13(float3 p) { p = frac(p * 0.1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
float hash12(float2 p) { float3 p3 = frac(float3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return frac((p3.x + p3.y) * p3.z); }
float vnoise(float3 p) {
    float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    float n000 = hash13(i), n100 = hash13(i + float3(1,0,0)), n010 = hash13(i + float3(0,1,0)), n110 = hash13(i + float3(1,1,0));
    float n001 = hash13(i + float3(0,0,1)), n101 = hash13(i + float3(1,0,1)), n011 = hash13(i + float3(0,1,1)), n111 = hash13(i + float3(1,1,1));
    return lerp(lerp(lerp(n000, n100, f.x), lerp(n010, n110, f.x), f.y), lerp(lerp(n001, n101, f.x), lerp(n011, n111, f.x), f.y), f.z);
}
float fbm3(float3 p) { float s = 0, a = .5; [unroll] for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + 17.1; a *= .5; } return s; }
float vnoise2(float2 p) {
    float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(hash12(i), hash12(i + float2(1,0)), f.x), lerp(hash12(i + float2(0,1)), hash12(i + float2(1,1)), f.x), f.y);
}
float fbm2(float2 p) { float s = 0, a = .5; [unroll] for (int i = 0; i < 5; i++) { s += a * vnoise2(p); p = p * 2.07 + 7.3; a *= .5; } return s; }
float3 noiseGrad(float3 p, float e) {
    float c = vnoise(p);
    return float3(vnoise(p + float3(e,0,0)) - c, vnoise(p + float3(0,e,0)) - c, vnoise(p + float3(0,0,e)) - c) / e;
}
// Value noise with its analytic gradient (xyz) and value (w): one lattice lookup instead of four.
float4 vnoiseD(float3 p) {
    float3 i = floor(p), f = frac(p);
    float3 u = f * f * (3 - 2 * f), du = 6 * f * (1 - f);
    float a = hash13(i), b = hash13(i + float3(1,0,0)), c = hash13(i + float3(0,1,0)), d = hash13(i + float3(1,1,0));
    float e = hash13(i + float3(0,0,1)), g = hash13(i + float3(1,0,1)), h = hash13(i + float3(0,1,1)), k = hash13(i + float3(1,1,1));
    float k1 = b - a, k2 = c - a, k3 = e - a, k4 = a - b - c + d, k5 = a - c - e + h, k6 = a - b - e + g, k7 = -a + b + c - d + e - g - h + k;
    float v = a + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x + k7 * u.x * u.y * u.z;
    float3 grad = du * float3(k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z, k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x, k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y);
    return float4(grad, v);
}
float3 srgbToLinear(float3 c) { return c <= 0.04045 ? c / 12.92 : pow(max((c + 0.055) / 1.055, 0), 2.4); }

// ------------------------------------------------------------------ mesh VS
struct VSIn {
    float3 pos : POSITION; float3 nrm : NORMAL; float4 col : COLOR; uint4 bi : BLENDINDICES; float4 bw : BLENDWEIGHT;
    float4 r0 : INST0; float4 r1 : INST1; float4 r2 : INST2; float4 tint : INST3; float4 mat : INST4;
};
struct PSIn {
    float4 pos : SV_Position;
    float3 wpos : WPOS;
    float3 nrm : NORMAL;
    float3 opos : OPOS;       // object/bind-space position for procedural detail
    float3 ax : AXX;          // world direction of the object's +x and +y axes (object-space textures)
    float3 ay : AXY;
    float4 col : COLOR;       // linear albedo, alpha
    // Water data (src/render/mesh.hpp setWaterFlow / setFallsCurtain); rigid meshes only. Centroid: far water is
    // seen nearly edge-on, and a pixel centre outside such a sliver would extrapolate the data wildly.
    centroid float4 flow : FLOW;
    centroid float2 wkind : WKIND;  // water kind (0 still, 1 flowing, 2 falling curtain), curtain height (m)
    nointerpolation float4 mat : MAT; // material, emissive, variation, _
    float clip : SV_ClipDistance0;
};

float3x4 boneAt(uint i) { return float3x4(bones[i * 3], bones[i * 3 + 1], bones[i * 3 + 2]); }

void transformVertex(VSIn v, out float3 wp, out float3 wn, out float3 ax, out float3 ay) {
    float3 p = v.pos, n = v.nrm, tx = float3(1, 0, 0), ty = float3(0, 1, 0);
    if (v.mat.y >= 0) {
        uint o = (uint)v.mat.y; float3 sp = 0, sn = 0, sx = 0, sy = 0;
        [unroll] for (int k = 0; k < 4; k++) {
            float w = v.bw[k]; if (w <= 0) continue;
            float3x4 m = boneAt(o + v.bi[k]);
            sp += w * mul(m, float4(p, 1)); sn += w * mul((float3x3)m, n);
            sx += w * mul((float3x3)m, tx); sy += w * mul((float3x3)m, ty);
        }
        p = sp; n = sn; tx = sx; ty = sy;
    }
    float3x4 w = float3x4(v.r0, v.r1, v.r2);
    wp = mul(w, float4(p, 1));
    float3 c0 = float3(w._11, w._21, w._31), c1 = float3(w._12, w._22, w._32), c2 = float3(w._13, w._23, w._33);
    wn = normalize(cross(c1, c2) * n.x + cross(c2, c0) * n.y + cross(c0, c1) * n.z);
    ax = mul((float3x3)w, tx); ay = mul((float3x3)w, ty);
}

PSIn VS_Mesh(VSIn v) {
    PSIn o; float3 wp, wn; transformVertex(v, wp, wn, o.ax, o.ay);
    bool rigid = v.mat.y < 0;
    // Open ocean wave vertex displacement (water kind 3, setOceanWave): rolling Gerstner swells out to the horizon.
    if (rigid && v.bi.y == 3 && fogParams.w < .5) {
        float shoreD = v.bw.x * 25.0;
        bool isLake = v.bw.z > 0.01;
        float lakeScale = isLake ? v.bw.z : 1.0;
        float shoreAtt = smoothstep(0.0, isLake ? 1.6 : 5.5, shoreD) * lakeScale;
        float farAtt = smoothstep(2600.0, 260.0, -wp.z);
        float2 sl;
        float4 wv = oceanWaves(wp.xz * (isLake ? 1.85 : 1.0), FTIME, shoreAtt, farAtt, 0, sl);
        wp += wv.xyz;
        wn = normalize(float3(-sl.x, 1.0, -sl.y));
    }
    // Flowing river vertex displacement (water kind 1, setWaterFlow): subtle 3D standing ripples & rapids.
    if (rigid && v.bi.y == 1 && fogParams.w < .5) {
        float2 vel = clamp((v.bw.xy * 255 - 128) / 16, -8, 8);
        float depth = saturate(v.bw.w) * 4.0;
        float sp = length(vel);
        float env = smoothstep(0.06, 0.35, depth) * smoothstep(90.0, 12.0, -wp.z) * saturate(sp * 0.85);
        if (env > 0.005) {
            float2 fd = vel / max(sp, 0.05), fn = float2(-fd.y, fd.x);
            float along = dot(wp.xz, fd), across = dot(wp.xz, fn);
            float ft = FTIME;
            float w1 = sin(along * 2.4 - ft * sp * 3.1 + sin(across * 1.9) * 1.4);
            float w2 = cos(along * 4.8 - ft * sp * 4.7 + across * 3.5);
            wp.y += (w1 * 0.014 + w2 * 0.007) * env * (0.7 + 0.7 * v.bw.z);
        }
    }
    // Stop-motion "boil": tiny per-step jitter of whole objects (miniature style only).
    if (STYLE > .5 && v.mat.w > 0) {
        float s = floor(skyAmb.w * 12 + .5);
        float3 j = float3(hash12(float2(v.mat.w * 91.7, s)), hash12(float2(v.mat.w * 37.3, s + 3.1)), hash12(float2(v.mat.w * 11.9, s + 7.7))) - .5;
        wp += j * 0.0025;
    }
    o.wpos = wp; o.nrm = wn; o.opos = v.pos;
    o.pos = mul(viewProj, float4(wp, 1));
    float m = round(v.col.a * 255); if (m == 0) m = v.mat.x;
    o.col = float4(srgbToLinear(v.col.rgb) * v.tint.rgb, v.tint.a);
    o.mat = float4(m, v.mat.z, v.mat.w, 0);
    // Skinned instances: the spare bone indices of single-bone vertices carry a hair strand direction (setStrand).
    o.flow = rigid ? v.bw : float4(v.bi.yzw, 0) / 255.0;
    o.wkind = rigid ? float2(v.bi.y, v.bi.z) : 0;
    // On High quality, clip the mirror floor/street plane itself out of the reflection pass so two-sided ground at
    // y == waterLevel never occludes the mirrored buildings, trees, fireplaces, and actors standing above it.
    o.clip = fogParams.w > .5 ? (wp.y - fogParams.z + (QUALITY > 1.5 ? -0.04 : 0.01)) : 1;
    return o;
}

float4 VS_Shadow(VSIn v, uint inst : SV_InstanceID) : SV_Position {
    float3 wp, wn, ax, ay; transformVertex(v, wp, wn, ax, ay);
    return mul(viewProj, float4(wp, 1)); // viewProj holds the light matrix during the shadow pass
}

// ------------------------------------------------------------------ lighting
#define REFLECT_PASS (fogParams.w > .5)
float shadowAt(float3 wp, float3 n) {
    if (counts.z < .5) return 1;
    bool lowQ = gQualityTier == 0;
    bool highQ = gQualityTier == 2;
    int maxC = lowQ ? 1 : 2;
    float invSz = backdropC.w > 0 ? backdropC.w : (1.0 / 2048.0);
    [unroll] for (int c = 0; c < 2; c++) {
        if (c >= maxC) break;
        // Normal offset (geometric normal) of ~2 texels of this cascade removes acne on bumpy snow.
        float nOff = c == 0 ? (highQ ? 0.032 : 0.05) : (highQ ? 0.14 : 0.2);
        float3 p = wp + n * nOff;
        float4 s = mul(shadowVP[c], float4(p, 1));
        float2 uv = float2(s.x * .5 + .5, .5 - s.y * .5);
        if (all(uv > 0.01) && all(uv < 0.99) && s.z < 1) {
            float bias = c == 0 ? (highQ ? 0.00055 : 0.0008) : (highQ ? 0.0011 : 0.0016);
            if (REFLECT_PASS || lowQ) return shadowMap.SampleCmpLevelZero(shadowCmp, float3(uv, c), s.z - bias);
            float soft = STYLE > .5 ? 1.0 : 1.8;
            if (highQ) {
                float texel = soft * 1.45 * invSz, sum = 0;
                [unroll] for (int k = 0; k < 16; k++) {
                    float r = sqrt((k + .5) / 16.0) * 2.5, a = k * 2.39996;
                    sum += shadowMap.SampleCmpLevelZero(shadowCmp, float3(uv + float2(cos(a), sin(a)) * r * texel, c), s.z - bias);
                }
                return sum / 16.0;
            }
            float texel = soft / 2048.0, sum = 0;
            // 8 bilinear-PCF taps on a golden-angle spiral (each tap filters 2x2 texels).
            [unroll] for (int k = 0; k < 8; k++) {
                float r = sqrt((k + .5) / 8) * 2.2, a = k * 2.39996;
                sum += shadowMap.SampleCmpLevelZero(shadowCmp, float3(uv + float2(cos(a), sin(a)) * r * texel, c), s.z - bias);
            }
            return sum / 8;
        }
    }
    return 1;
}

float D_GGX(float nh, float a) { float a2 = a * a; float d = nh * nh * (a2 - 1) + 1; return a2 / (PI * d * d); }

struct Surf { float3 albedo; float3 n; float rough; float spec; float wrap; float sheen; float sss; float3 sssColor; float3 emit; float rim; float glint; float ao; float foam; float specMax; float3 hairT; float aniso; };

float3 fogApply(float3 col, float3 wp) {
    float3 d = wp - camPos.xyz; float dist = length(d);
    float h = max(wp.y, 0);
    float f = 1 - exp(-max(dist - fogParams.y, 0) * fogColor.w * exp(-h * fogParams.x));
    return lerp(col, fogColor.rgb, saturate(f));
}

float3 lightSurface(Surf s, float3 wp, float3 V, float sh) {
    float3 N = s.n, L = normalize(sunDir.xyz);
    float nl = dot(N, L), nv = saturate(dot(N, V));
    float diff = saturate((nl + s.wrap) / (1 + s.wrap));
    float3 col = 0;
    float3 H = normalize(L + V); float nh = saturate(dot(N, H));
    float a = max(s.rough * s.rough, 0.002);
    float F = s.spec + (1 - s.spec) * pow(1 - saturate(dot(H, V)), 5);
    float specTerm = min(D_GGX(nh, a) * F * 0.25 / max(nv * saturate(nl) + 0.15, 0.15) * saturate(nl), s.specMax);
    float3 sun = sunColor.rgb * (1 - sunColor.w * 0.08 * sin(TIME * 23.0));
    col += s.albedo * sun * diff * sh / PI * PI * 0.32;
    col += sun * specTerm * sh * 0.32;
    // Hair (Kajiya-Kay): a sharp white band and a broader, fainter one, shifted along the strands.
    float3 T1 = normalize(s.hairT + N * .08 + 1e-5), T2 = normalize(s.hairT - N * .12 + 1e-5);
    if (s.aniso > 0) {
        float t1 = dot(T1, H), t2 = dot(T2, H);
        float k1 = pow(saturate(sqrt(1 - t1 * t1)), 260), k2 = pow(saturate(sqrt(1 - t2 * t2)), 60);
        col += sun * sh * saturate(nl * 2 + .3) * (k1 * .14 + k2 * .025) * s.aniso;
    }
    // Subsurface: light bleeding into the shadowed side.
    col += s.sssColor * s.sss * sun * 0.06 * saturate(1 - abs(nl)) ;
    // Sheen (cloth, fur, felt).
    col += s.albedo * s.sheen * pow(1 - nv, 3) * (sun * 0.15 * (0.3 + 0.7 * sh) + skyAmb.rgb * 0.4);
    // Hemisphere ambient.
    float up = N.y * .5 + .5;
    float3 amb = lerp(groundAmb.rgb, skyAmb.rgb, up) * s.ao;
    col += s.albedo * amb;
    // Rim light (feature-animation edge light, stronger in storybook style).
    col += rimColor.rgb * s.rim * pow(1 - nv, 4) * (STYLE > .5 ? .35 : 1.0) * (0.4 + 0.6 * up);
    // Point lights (D3D11: only the ones listed for this draw; the index stays uniform across the draw).
    int nlights = (int)counts.x;
    bool lowQ = gQualityTier == 0;
    bool highQ = gQualityTier == 2;
#ifndef __spirv__
    const bool listed = drawLightCount.x != 0xffffffffu;
    int nloop = listed ? min((int)drawLightCount.x, nlights) : nlights;
#else
    int nloop = nlights;
#endif
    for (int j = 0; j < nloop; j++) {
#ifndef __spirv__
        int i = listed ? (int)drawLight[j].x : j;
#else
        int i = j;
#endif
        float3 d = lightPos[i].xyz - wp; float dist = length(d); float r = lightPos[i].w;
        if (dist > r) continue;
        float3 l = d / dist;
        float att = saturate(1 - dist / r); att *= att; att /= (1 + dist * dist * 0.4);
        float fl = 1 - lightCol[i].w * (0.18 * sin(TIME * 17.0 + i * 3.1) + 0.12 * sin(TIME * 31.0 + i * 1.7));
        float pl = saturate((dot(N, l) + s.wrap) / (1 + s.wrap));
        if (lowQ) {
            col += lightCol[i].rgb * fl * att * (s.albedo * pl);
            continue;
        }
        float3 hh = normalize(l + V);
        col += lightCol[i].rgb * fl * att * (s.albedo * pl + D_GGX(saturate(dot(N, hh)), a) * F * 0.08 * saturate(dot(N, l)));
        if (s.aniso > 0) { float t1 = dot(T1, hh); col += lightCol[i].rgb * fl * att * pow(saturate(sqrt(1 - t1 * t1)), 260) * .08 * saturate(dot(N, l) * 2 + .3) * s.aniso; }
    }
    // Glints (snow crystals, glitter).
    if (s.glint > 0 && !REFLECT_PASS && !lowQ) {
        float3 cell = floor(wp * (STYLE > .5 ? 260 : 180));
        float h = hash13(cell);
        float3 gn = normalize(float3(hash13(cell + 1.7), hash13(cell + 5.1), hash13(cell + 9.3)) * 2 - 1 + N * 1.2);
        float g = pow(saturate(dot(reflect(-V, gn), L)), 900) * step(0.82, h);
        float3 gc = STYLE > .5 ? lerp(float3(1, .85, .6), float3(.7, .85, 1), hash13(cell + 3.3)) : float3(1, 1, 1);
        col += gc * g * s.glint * sun * 3.5 * sh;
        // Point-light glints too (warm sparkles around lamps; up to 4 nearest/active lights on High).
        if (highQ) {
            int gMax = min(nloop, 4);
            [loop] for (int gj = 0; gj < gMax; gj++) {
#ifndef __spirv__
                int gi = listed ? (int)drawLight[gj].x : gj;
#else
                int gi = gj;
#endif
                float3 d = lightPos[gi].xyz - wp; float dl = length(d);
                if (dl < lightPos[gi].w) col += lightCol[gi].rgb * pow(saturate(dot(reflect(-V, gn), d / max(dl, 1e-3))), 550) * step(0.85, h) * s.glint * 1.85;
            }
        } else if (nlights > 0) {
            float3 d = lightPos[0].xyz - wp; float dl = length(d);
            if (dl < lightPos[0].w) col += lightCol[0].rgb * pow(saturate(dot(reflect(-V, gn), d / dl)), 600) * step(0.86, h) * s.glint * 2;
        }
    }
    return col + s.emit;
}

// ------------------------------------------------------------------ materials
float3 bumpNormal(float3 n, float3 p, float freq, float amp) {
    if (REFLECT_PASS) return n;  // reflections are blurred; skip micro detail
    if (gQualityTier == 0 && length(p - camPos.xyz) > 18.0 && freq > 2.0) return n;
    float3 g = vnoiseD(p * freq).xyz;
    g -= n * dot(g, n);
    return normalize(n - g * amp);
}

float3 triPattern(float3 p, float3 n) { return abs(n); }

// ------------------------------------------------------------------ material textures
// Triplanar mapping of the texture arrays. Each projection's tangent frame is a pair of fixed axes (u along T,
// the image's up along B), so the normal map's xy map straight onto them; the geometric normal is blended in
// with the whiteout blend. Gradients are taken once, outside all flow control (static globals), and every
// fetch is a SampleGrad, so projections and materials can be skipped by branches.
#define TEX_ON (counts.w > .5 && !REFLECT_PASS)
struct Tex { float3 alb; float3 n; float rough; };
static float3 gWdx, gWdy, gOdx, gOdy;   // screen gradients of world and object position (object: in metres)
static float3x3 gObj;                  // rows: the object's x, y, z axes in world space
static float gObjScale;                // metres per object unit (instances are often scaled unit meshes)

float3 unpackN(float2 xy) { float2 t = xy * 2 - 1; return float3(t, sqrt(saturate(1 - dot(t, t)))); }
// The layer's average colour (its last mip): textures modulate the set's paint around it.
float3 texMean(float layer) { return matAlb.SampleLevel(wrapAniso, float3(.5, .5, layer), 12).rgb; }

// p: position in tiles; N: unit normal in the same space; dx, dy: gradients of p. nrm: also fetch the surface
// layer (normal, roughness); without it t.n = N and t.rough = .8.
Tex triTexN(float layer, float3 p, float3 N, float3 dx, float3 dy, float sharp, bool nrm) {
    float3 w = pow(abs(N), sharp); w /= dot(w, 1);
    float4 A = 0, S = 0; float3 nn = 0;
    [branch] if (w.x > .02) {
        float3 uv = float3(p.z, -p.y, layer);
        float4 a = matAlb.SampleGrad(wrapAniso, uv, float2(dx.z, -dx.y), float2(dy.z, -dy.y));
        float4 s = nrm ? matSurf.SampleGrad(wrapAniso, uv, float2(dx.z, -dx.y), float2(dy.z, -dy.y)) : float4(.5, .5, .8, 1);
        float3 t = unpackN(s.xy); nn += w.x * float3(abs(t.z) * N.x, t.y + N.y, t.x + N.z); A += w.x * a; S += w.x * s;
    }
    [branch] if (w.y > .02) {
        float3 uv = float3(p.x, -p.z, layer);
        float4 a = matAlb.SampleGrad(wrapAniso, uv, float2(dx.x, -dx.z), float2(dy.x, -dy.z));
        float4 s = nrm ? matSurf.SampleGrad(wrapAniso, uv, float2(dx.x, -dx.z), float2(dy.x, -dy.z)) : float4(.5, .5, .8, 1);
        float3 t = unpackN(s.xy); nn += w.y * float3(t.x + N.x, abs(t.z) * N.y, t.y + N.z); A += w.y * a; S += w.y * s;
    }
    [branch] if (w.z > .02) {
        float3 uv = float3(p.x, -p.y, layer);
        float4 a = matAlb.SampleGrad(wrapAniso, uv, float2(dx.x, -dx.y), float2(dy.x, -dy.y));
        float4 s = nrm ? matSurf.SampleGrad(wrapAniso, uv, float2(dx.x, -dx.y), float2(dy.x, -dy.y)) : float4(.5, .5, .8, 1);
        float3 t = unpackN(s.xy); nn += w.z * float3(t.x + N.x, t.y + N.y, abs(t.z) * N.z); A += w.z * a; S += w.z * s;
    }
    float tw = max(dot(w, float3(w.x > .02, w.y > .02, w.z > .02)), 1e-4);
    Tex t; t.alb = A.rgb / tw; t.n = nrm ? normalize(nn + N * 1e-4) : N; t.rough = S.b / tw;
    return t;
}
Tex triTex(float layer, float3 p, float3 N, float3 dx, float3 dy, float sharp) { return triTexN(layer, p, N, dx, dy, sharp, true); }
// World-space projection (static sets): tile = metres per repeat.
Tex texWorld(float layer, float3 wp, float3 N, float tile) {
    return triTex(layer, wp / tile, N, gWdx / tile, gWdy / tile, 4);
}
// Object-space projection (actors and props that move): the texture is carried by the object; the normal is
// mapped into object space and back. tile is in metres, whatever the instance's scale.
Tex texObject(float layer, float3 op, float3 N, float tile) {
    float3 No = normalize(mul(gObj, N));
    float t2 = tile / gObjScale;
    Tex t = triTex(layer, op / t2, No, gOdx / tile, gOdy / tile, 4);
    t.n = normalize(mul(t.n, gObj));
    return t;
}
// Applies a texture around the surface's own paint: ka albedo detail, kn relief, kr roughness.
void applyTex(inout Surf s, Tex t, float layer, float3 N, float ka, float kn, float kr) {
    s.albedo *= lerp(1, t.alb / max(texMean(layer), .02), ka);
    s.n = normalize(s.n + (t.n - N) * kn);
    s.rough = lerp(s.rough, t.rough, kr);
}
// Landscape-scale surfaces: a near tiling and a far tiling (8x larger, offset) blended by distance, so the
// repeat never shows as a regular grid on far walls; the far tiling also breaks up the near one.
Tex texDist(float layer, float3 wp, float3 N, float tile, float d0, float d1) {
    Tex r;
    r.alb = 0; r.n = N; r.rough = .8;
    if (gQualityTier == 0) {
        r = texWorld(layer, wp, N, tile * 1.8);
    } else {
        float f = saturate((length(wp - camPos.xyz) - d0) / (d1 - d0));
        Tex a, b;
        a.alb = 0; a.n = N; a.rough = .8;
        [branch] if (f < .999) a = texWorld(layer, wp, N, tile);
        float3 q = float3(1, 1, -1), ts = tile * 8;
        b = triTex(layer, (wp.zyx * q + 91.7) / ts, N.zyx * q, gWdx.zyx * q / ts, gWdy.zyx * q / ts, 4);
        b.n = b.n.zyx * float3(-1, 1, 1);
        if (f >= .999) {
            r = b;
        } else {
            float3 mean = max(texMean(layer), .02);
            r.alb = lerp(a.alb * lerp(1, b.alb / mean, .6), b.alb, f);
            r.n = normalize(lerp(normalize(a.n + (b.n - N) * .6), b.n, f));
            r.rough = lerp(a.rough, b.rough, f);
        }
    }
    return r;
}

// ------------------------------------------------------------------ water
// Flow mapping: the water layer (ripple normals; foam in its third channel) is carried along the flow by two
// copies half a cycle apart, each reset while its weight is zero, so the pattern runs with the water without
// ever stretching far. Each cycle jumps to a fresh offset so the resets never repeat.
void flowLayer(float3 wp, float2 vel, float tile, float period, float phase, bool tex, out float2 nxy, out float foam) {
    float c = TIME / period + phase;
    float p0 = frac(c), p1 = frac(c + .5), w0 = 1 - abs(2 * p0 - 1);
    float2 base = float2(wp.x, -wp.z) / tile, v = float2(vel.x, -vel.y) * period / tile;
    float2 uv0 = base - v * p0 + float2(.31, .17) * floor(c), uv1 = base - v * p1 + float2(.73, .41) * floor(c + .5);
    float4 s0, s1;
    if (tex) {
        float2 dx = float2(gWdx.x, -gWdx.z) / tile, dy = float2(gWdy.x, -gWdy.z) / tile;
        s0 = matSurf.SampleGrad(wrapAniso, float3(uv0, T_WATER), dx, dy);
        s1 = matSurf.SampleGrad(wrapAniso, float3(uv1, T_WATER), dx, dy);
    } else {   // procedural: value-noise slopes and blobs
        float4 a = vnoiseD(float3(uv0 * 5, 0)), b = vnoiseD(float3(uv1 * 5, 3.7));
        s0 = float4(.5 - a.xy * .06, smoothstep(.55, .85, a.w), 0); s1 = float4(.5 - b.xy * .06, smoothstep(.55, .85, b.w), 0);
    }
    float4 s = lerp(s1, s0, w0);
    nxy = s.xy * 2 - 1; foam = s.z;
}

// One layer of falling strands. Texture rows are flight time from the brink, so a packet of water keeps its
// row as it falls and stretches as it speeds up; the rows scroll with the clock. Returns normal xy and density.
float3 fallsLayer(float ox, float tf, float spd, float k, float wx, float off, bool tex) {
    float2 uv = float2(ox / wx + off, (tf - TIME) * k + off * 2.3);
    float dyr = -k / spd;   // d(row) / d(object y)
    float2 gx = float2(gOdx.x / wx, gOdx.y * dyr), gy = float2(gOdy.x / wx, gOdy.y * dyr);
    float3 r;
    if (tex) {
        float4 s = matSurf.SampleGrad(wrapAniso, float3(uv, T_FALLS), gx, gy);
        r = float3(s.xy * 2 - 1, saturate((s.z - .2) / .6));
    } else {
        float a = vnoise(float3(uv.x * 14, uv.y * 3, off * 9)) * .6 + vnoise(float3(uv.x * 31, uv.y * 7, off * 5)) * .4;
        r = float3(0, 0, smoothstep(.25, .75, a));
    }
    return r;
}

// ------------------------------------------------------------------ Claudia's face (M_SKINFINE)
// Painted per pixel in her face frame (src/art/characters.cpp kFaceO, kFaceK, kEyeOpen): centimetres of a real head,
// eye level at 0, +x her left, +z forward. px is a pixel's footprint in those centimetres; features finer than it fade
// to their average. Returns the colour and how much of the pixel is lip (glossier).
float segDist(float2 p, float2 a, float2 b, out float t) { float2 ab = b - a; t = saturate(dot(p - a, ab) / dot(ab, ab)); return length(p - a - ab * t); }
float4 claudiaFace(float3 c, float3 q, float px) {
    float ax = abs(q.x), aa = max(px, .015), eyeMin = 9;
    // Eye openings: the cut walls of the lids pinkish, a dark lash line along the upper lid, thickest at the outer
    // corner, a wet pink rim below.
    [unroll] for (int s = -1; s <= 1; s += 2) {
        float2 e2 = float2(q.x - s * 3.1, q.y - .1); float ca = cos(s * .07), sa = sin(s * .07);
        float2 r = float2(e2.x * ca + e2.y * sa, -e2.x * sa + e2.y * ca);
        float e = sqrt(r.x * r.x / (1.48 * 1.48) + r.y * r.y / (.58 * .58));
        eyeMin = min(eyeMin, e);
        if (abs(e2.x) > 2.4 || abs(e2.y) > 2.2 || q.z < 5.5) continue;
        float d = (e - 1) * .58, outer = r.x * s;
        c = lerp(c, float3(.62, .38, .34), smoothstep(aa, -aa, d) * .7);
        float liner = lerp(.06, .16, smoothstep(-1.2, 1.3, outer)) * smoothstep(-1.65, -1.2, outer);
        if (r.y > -.1) c = lerp(c, float3(.04, .03, .03), smoothstep(liner + aa, liner - aa, d) * smoothstep(-aa, aa, d + .02) * .9);
        else c = lerp(c, float3(.72, .45, .42), smoothstep(.09 + aa, .09 - aa, d) * smoothstep(-aa, aa, d) * .45);
    }
    // A faint flush over the cheeks and the nose.
    float blush = .45 * exp(-pow((ax - 3.7) / 1.8, 2) - pow((q.y + 3.3) / 1.6, 2)) + .3 * exp(-pow(q.x / .9, 2) - pow((q.y + 3.2) / .9, 2));
    c = lerp(c, c * float3(1.02, .86, .83), blush);
    // Freckles: dense across the nose and the cheeks, sparser on the forehead, none round the mouth or the eyes.
    float dens = (exp(-pow(q.x / 4.8, 2) - pow((q.y + 2) / 2, 2)) + .35 * exp(-pow(q.x / 6, 2) - pow((q.y - 1) / 2.5, 2)))
               * smoothstep(-5.4, -4.3, q.y) * smoothstep(1.5, 1.9, eyeMin);
    float3 freck = c * float3(.8, .6, .48);
    float fk = saturate((px - .07) / .15);   // 0: each freckle drawn; 1: their average tint
    if (dens > .05 && fk < 1) {
        float2 cell = floor(q.xy / .4);
        [unroll] for (int j = -1; j <= 1; j++) [unroll] for (int i = -1; i <= 1; i++) {
            float2 id = cell + float2(i, j);
            if (hash12(id + 37.1) > dens * .75) continue;
            float2 fp = (id + float2(hash12(id + 11.3), hash12(id + 73.7))) * .4;
            float rr = .06 + .08 * hash12(id + 5.1), dd = length(q.xy - fp);
            c = lerp(c, freck, (.45 + .4 * hash12(id + 91.7)) * smoothstep(rr + aa * .5, rr * .4, dd) * (1 - fk));
        }
    }
    c = lerp(c, freck, dens * .12 * fk);
    // Brows: dark, fairly straight with a soft arch, tapering outward, drawn with the grain of the hairs.
    if (q.z > 6 && q.y > 1.3 && q.y < 3.1 && ax < 5.6) {
        const float2 b0 = float2(1.25, 2), b1 = float2(2.6, 2.42), b2 = float2(3.8, 2.52), b3 = float2(5, 2.12);
        float2 p = float2(ax, q.y); float t0, t1, t2;
        float d0 = segDist(p, b0, b1, t0), d1 = segDist(p, b1, b2, t1), d2 = segDist(p, b2, b3, t2);
        float d = min(d0, min(d1, d2)), tb = d == d0 ? t0 / 3 : d == d1 ? (1 + t1) / 3 : (2 + t2) / 3;
        float w = lerp(.4, .16, smoothstep(0, 1, tb));
        float hairs = vnoise(float3(q.x * 9, q.y * 2.5 + q.x * 1.5, 3.3));
        c = lerp(c, float3(.016, .011, .01) * (.8 + .6 * hairs), smoothstep(w + aa, w * .6 - aa, d) * (.85 + .15 * hairs));
    }
    // Lips: muted rose with a cupid's bow, the upper a shade darker, the line between them darker still.
    float lip = 0;
    if (q.z > 7.8 && ax < 2.6 && q.y < -5.9 && q.y > -8.4) {
        float peak = .12 * exp(-pow((ax - .48) / .3, 2)), dip = .1 * exp(-pow(q.x / .2, 2));
        float yTop = -6.32 + peak - dip - .6 * pow(smoothstep(.7, 2.4, ax), 2), yBot = -8 + .75 * pow(ax / 2.1, 2), yMid = -7.02 + .07 * pow(ax / 2.3, 2);
        lip = smoothstep(-aa, aa, yTop - q.y) * smoothstep(-aa, aa, q.y - yBot);
        float3 lc = float3(.48, .14, .12) * (q.y > yMid ? .94 : 1.06);
        lc = lerp(lc, float3(.2, .06, .05), smoothstep(.07 + aa, .07 - aa, abs(q.y - yMid)));
        c = lerp(c, lc, lip);
    }
    return float4(c, lip);
}

float brickPattern(float3 wp, float3 n) {
    float2 uv = abs(n.x) > abs(n.z) ? wp.zy : wp.xy;
    if (abs(n.y) > .7) return 1;
    float2 b = uv / float2(0.24, 0.075);
    b.x += floor(b.y) * 0.5;
    float2 f = frac(b);
    float mortar = step(0.07, f.x) * step(0.1, f.y);
    return mortar * (0.85 + 0.3 * hash12(floor(b)));
}

Surf material(PSIn i, float3 V) {
    Surf s;
    float m = i.mat.x;
    float3 N = normalize(i.nrm);
    float3 wp = i.wpos, op = i.opos;
    float var = i.mat.z;
    bool mini = STYLE > .5;
    gObjScale = max(length(i.ax), 1e-4);
    gWdx = ddx(wp); gWdy = ddy(wp); gOdx = ddx(op) * gObjScale; gOdy = ddy(op) * gObjScale;
    float2 sdx = ddx(i.flow.xy), sdy = ddy(i.flow.xy);
    { float3 ax = normalize(i.ax + 1e-7), ay = normalize(i.ay - ax * dot(i.ay, ax) + 1e-7); gObj = float3x3(ax, ay, cross(ax, ay)); }
    bool tex = TEX_ON;
    s.albedo = i.col.rgb; s.n = N; s.rough = .7; s.spec = .03; s.wrap = .15; s.sheen = 0; s.sss = 0; s.sssColor = 0;
    s.emit = 0; s.rim = .35; s.glint = 0; s.ao = 1; s.foam = 0; s.specMax = 1e9; s.hairT = 0; s.aniso = 0;
    // Texture strengths: the storybook surfaces are smoother, the miniature's are hand-made objects.
    float kS = mini ? 1 : .7;
    if (m == 45) { // painted wooden signboard (textures/signs): wood board + gold-leaf / hand-painted lettering
        float4 sg = signTex.SampleGrad(wrapAniso, float3(saturate(i.flow.xy), round(i.flow.z * 255)), sdx, sdy);
        float gold = sg.a;
        s.albedo = sg.rgb * i.col.rgb;
        s.rough = lerp(mini ? .62 : .48, mini ? .38 : .22, gold);
        s.spec = lerp(.04, mini ? .45 : .82, gold);
        s.wrap = lerp(.18, .08, gold);
        s.rim = lerp(.12, .32, gold);
        s.glint = mini ? gold * .25 : 0;
        // Gentle self-lit sheen on the gold lettering so night signs remain legible in street/moonlight.
        s.emit = sg.rgb * gold * (mini ? .14 : .12);
        if (tex) {
            Tex wd = texObject(T_WOOD_PAINT, op + var * 2.9, N, 1.1);
            float bk = (1 - gold * .75) * (mini ? .55 : .28);
            s.albedo *= lerp(1, wd.alb / max(texMean(T_WOOD_PAINT), .02), bk);
            s.n = normalize(s.n + (wd.n - N) * (mini ? .55 : .25) * (1 - gold * .5));
        } else if (mini) {
            s.n = bumpNormal(N, wp, 60, .12 * (1 - gold * .5));
        }
    } else if (m == 44) { // a tree cut out of a photograph, lit as a soft volume: the photograph carries its own shading
        float4 ph = photoTreeAt(i.opos);
        clip(ph.a - .5);
        // The photographs' shadows are blue with their clear skies; part of that cast goes, so the set's light colours them.
        ph.rgb = lerp(dot(ph.rgb, float3(.2126, .7152, .0722)).xxx, ph.rgb, .6);
        s.albedo = ph.rgb * i.col.rgb; s.n = normalize(N + float3(0, .7, 0)); s.rough = .9; s.spec = .01; s.wrap = .6; s.rim = 0;
        s.sss = .25; s.sssColor = s.albedo * .5;
    } else if (m == 1 || m == 30) { // cloth / felt
        s.rough = .85; s.sheen = mini ? .9 : .5; s.wrap = .3;
        if (tex) {
            bool felt = mini || m == 30; float L = felt ? T_FELT : T_CLOTH;
            applyTex(s, texObject(L, op + var * 3.1, N, felt ? .16 : .09), L, N, felt ? .85 : .5, felt ? .8 : .45, 0);
        } else if (mini) { s.n = bumpNormal(N, op + var, 160, .35); s.albedo *= .9 + .2 * vnoise(op * 400); }
        else s.n = bumpNormal(N, op + var, 60, .08);
    } else if (m == 2) { // knit
        s.rough = .9; s.sheen = .8; s.wrap = .35;
        if (tex) applyTex(s, texObject(T_KNIT, op, N, mini ? .075 : .1), T_KNIT, N, .9, .9 * kS + .1, 0);
        else {
            float rows = frac(op.y * 70 + 0.25 * sin(op.x * 220 + op.z * 220));
            s.albedo *= .8 + .25 * smoothstep(.2, .5, rows) * smoothstep(.95, .6, rows);
            s.n = bumpNormal(N, op, mini ? 240 : 140, mini ? .3 : .15);
        }
    } else if (m == 3) { // skin
        s.rough = mini ? .55 : .45; s.spec = .028; s.wrap = .5; s.sss = 1; s.sssColor = float3(1, .35, .25) * s.albedo; s.rim = .5;
        if (mini) { // fingerprinted modelling clay
            if (tex) applyTex(s, texObject(T_CLAY, op + var * 2.3, N, .1), T_CLAY, N, .35, .7, .3);
            else {
                float fp = sin(dot(op, float3(310, 170, 260)) + 4 * vnoise(op * 60));
                s.n = bumpNormal(N, op * 1.0 + var, 90, .25); s.n = normalize(s.n + (fp * .04) * normalize(cross(N, float3(.3, 1, .2))));
            }
        }
    } else if (m == 4) { // fur
        s.rough = .8; s.sheen = 1.1; s.wrap = .45; s.sss = .4; s.sssColor = float3(1, .9, .8) * s.albedo; s.rim = .8;
        float strands = vnoise(float3(op.x * 140, op.y * 30, op.z * 140) + var * 10);
        s.albedo *= .88 + .2 * strands;
        s.n = bumpNormal(N, op + var, mini ? 120 : 45, mini ? .4 : .2);
    } else if (m == 5) { // snow
        float n1 = vnoise(wp * 1.3) * .75 + vnoise(wp * 2.9) * .25;
        s.albedo = i.col.rgb * (0.94 + 0.1 * n1);
        s.rough = .75; s.spec = .02; s.wrap = .35; s.sss = .9; s.sssColor = float3(.45, .7, 1.0); s.rim = .15;
        s.glint = mini ? 1.4 : 1.0;
        s.n = bumpNormal(N, wp, mini ? 9 : 3.5, mini ? .55 : .35);   // ploughed and drifted relief
        float snowNear = smoothstep(90, 60, length(wp - camPos.xyz));
        if (tex && snowNear > 0) {
            // Fresh-snow grain (cotton wool on the miniature set) and wind ripples over the relief. Faded out by 90 m:
            // there the micro-normal is gone anyway (shadeSurface) and the grain is below a pixel.
            float L = mini ? T_COTTON : T_SNOW;
            Tex g = texWorld(L, wp, N, mini ? .5 : 1.3), d = texWorld(T_SNOW_DRIFT, wp, N, 4.5);
            s.albedo *= lerp(1, g.alb / max(texMean(L), .02), (mini ? .45 : .3) * snowNear) * lerp(1, d.alb / max(texMean(T_SNOW_DRIFT), .02), .35 * snowNear);
            s.n = normalize(s.n + ((g.n - N) * (mini ? .8 : .45) + (d.n - N) * .5) * snowNear);
        } else if (!tex && mini) s.albedo *= .96 + .06 * vnoise(wp * 40); // cotton wadding
    } else if (m == 6) { // ice
        s.rough = .06; s.spec = .04; s.wrap = 0; s.rim = .1;
        float dust = smoothstep(.60, .86, fbm3(wp * float3(.6, .6, .6)));
        s.albedo = lerp(i.col.rgb, float3(.84, .89, .95), dust * .30);
        if (tex) {
            // Skaters' scratches subtly texturing the surface while preserving crisp mirror reflections of skaters;
            // dark M_ICE sheets stand in for open water and wet asphalt.
            float lum = dot(i.col.rgb, float3(.2126, .7152, .0722)), k = smoothstep(.12, .3, lum);
            Tex c = texDist(T_ICE, wp, N, 3.2, 20, 70), r = texWorld(T_ICE_RINK, wp, N, 1.7);
            s.albedo *= lerp(1, c.alb / max(texMean(T_ICE), .02), .10 * k);
            float sc = saturate((r.alb.g - texMean(T_ICE_RINK).g) * 2.4) * k;
            s.albedo = lerp(s.albedo, float3(.82, .87, .93), sc * .24);
            s.rough = lerp(s.rough, min(r.rough, .16), .38 * k);
            s.n = normalize(N + ((c.n - N) * .05 + (r.n - N) * .18) * k);
        } else {
            float scratch = vnoise(float3(wp.x * 3, 0, wp.z * 40)) * vnoise(float3(wp.x * 40, 0, wp.z * 3));
            s.rough += scratch * .10;
        }
    } else if (m == 7) { // water
        s.rough = .05; s.spec = .02; s.wrap = 0; s.rim = 0;
        float t = FTIME;
        if (i.wkind.x > .5 && i.wkind.x < 1.5) {
            // Photorealistic flowing mountain river (Zion Canyon Plates 6-9, 15): crisp multi-scale advected wavelets,
            // clear refracted cobbled shallows, vivid reflections of fairy lights/fire/canyon, boulder pillows & wakes.
            float2 vel = clamp((i.flow.xy * 255 - 128) / 16, -8, 8);
            float foamAmt = saturate(i.flow.z), depth = saturate(i.flow.w) * 4;
            float sp = length(vel);
            float2 fd = sp > 0.05 ? vel / sp : float2(0, 1);
            float2 fn = float2(-fd.y, fd.x);
            float sc = mini ? 1.5 : 1.0, ph = vnoise(wp * .17);
            float2 nxy = 0; float fT = 0;
            [unroll] for (int o = 0; o < 3; o++) {
                float tile = sc * (o == 0 ? 1.15 : o == 1 ? 3.8 : 13.0), period = o == 0 ? .42 : o == 1 ? 1.15 : 3.2;
                float2 n2; float f2;
                flowLayer(wp, vel * 1.15, tile, period, ph + o * .37, tex, n2, f2);
                nxy += n2 * (o == 0 ? 1.0 : o == 1 ? .82 : .65);
                if (o < 2) fT += f2 * (o == 0 ? .62 : .38);
            }
            // Add crisp directional current chop running along local stream tangent (breaks tree/fire lights into glints).
            float along = dot(wp.xz, fd), across = dot(wp.xz, fn);
            float fp = max(length(gWdx), length(gWdy)) + 1e-4;
            float chopFade = saturate(0.85 / (fp * 5.0) - 0.25);
            float c1 = sin(along * 5.2 - t * (sp * 4.2 + 1.8) + sin(across * 3.1) * 1.6);
            float c2 = cos(along * 11.5 - t * (sp * 6.8 + 2.4) + across * 6.4);
            nxy += (fd * (c1 * 0.26 + c2 * 0.14) + fn * (c2 * 0.16 - c1 * 0.10)) * chopFade * (0.45 + 0.55 * saturate(sp));
            float rough = saturate(sp / 2.2);
            s.n = normalize(N + float3(nxy.x, 0, nxy.y) * (.22 + .24 * rough) * (mini ? 1.25 : 1.0));
            // Physically refracted cobbled/sandstone riverbed visible through crystal-clear shallows.
            float3 Vv = normalize(camPos.xyz - wp);
            float cosv = max(Vv.y, .14);
            float2 bedXZ = wp.xz - Vv.xz / cosv * depth * .72 + nxy * depth * .16;
            float3 bed = float3(.18, .14, .11);
            if (tex) {
                Tex b = texWorld(T_ROCK_BOULDER, float3(bedXZ.x, wp.y - depth, bedXZ.y), float3(0, 1, 0), .75);
                bed *= b.alb / max(texMean(T_ROCK_BOULDER), .02);
            }
            float3 Tr = exp(-(float3(.62, .22, .16) + .22) * depth * (1 + 1 / cosv));
            float3 deepCol = i.col.rgb * float3(0.45, 0.65, 0.72);
            s.albedo = bed * Tr + deepCol * (1 - Tr);
            // Crisp lacy aerated foam on boulder pillows, trailing wakes, rapids, and animated bank-lap ripples.
            float bankLap = (1.0 - smoothstep(0.0, 0.24, depth)) * (0.45 + 0.55 * sin(along * 3.5 - t * 2.8 + fT * 4.0));
            float foamDrive = saturate(foamAmt * 1.08 + bankLap * 0.42);
            float cover = saturate((fT - (1.0 - foamDrive)) * 3.6 + foamAmt * foamAmt * .52);
            float px = max(length(gWdx), length(gWdy)) / (1.1 * sc);
            cover = lerp(cover, smoothstep(.24, .85, foamAmt), saturate((px - .15) / .5));
            s.foam = cover;
            s.albedo = lerp(s.albedo, float3(.86, .90, .94), cover);
            s.n = normalize(lerp(s.n, N, cover * .52));
            s.specMax = 30;
            s.rough = lerp(.045, .68, cover); s.wrap = .38 * cover; s.sss = .45 * cover + .18 * saturate(rough) * (1 - cover);
            s.sssColor = lerp(float3(.14, .44, .46), float3(.72, .84, .90), cover);
            s.glint = .28 * cover;
            if (i.mat.y > 0) s.emit += s.albedo * i.mat.y * .42;
        } else if (i.wkind.x > 2.5) {
            // Open Arctic ocean swells (plate 23) & alpine lake swells (plate 22): Gerstner swell normals +
            // multi-octave wind chop + cold teal crest subsurface glow + whitecaps + shoreline wave-lap/brash foam.
            float ft = FTIME;
            float fp = max(length(gWdx), length(gWdy)) + 1e-4;
            float shoreD = i.flow.x * 25.0;
            float floeMask = saturate(i.flow.y);
            bool isLake = i.flow.z > 0.01;
            float lakeScale = isLake ? i.flow.z : 1.0;
            float shoreAtt = smoothstep(0.0, isLake ? 1.6 : 5.5, shoreD) * lakeScale;
            float farAtt = smoothstep(2600.0, 260.0, -wp.z);
            float2 sl;
            float4 wv = oceanWaves(wp.xz * (isLake ? 1.85 : 1.0), ft, shoreAtt, farAtt, fp, sl);
            float sc = mini ? 1.4 : 1.0;
            float chopFade = saturate(1.8 / (fp * 5.0) - 0.35);
            float foamTex = 0.5;
            if (tex) {
                float tile1 = (isLake ? 1.4 : 2.4) * sc, tile2 = (isLake ? 3.8 : 6.5) * sc;
                float2 u0 = wp.xz / float2(tile1 * 1.4, tile1) + float2(0.025, -0.09) * ft;
                float2 u1 = wp.xz / float2(tile2, tile2 * 1.3) + float2(-0.018, -0.055) * ft + 0.41;
                float2 dx0 = gWdx.xz / float2(tile1 * 1.4, tile1), dy0 = gWdy.xz / float2(tile1 * 1.4, tile1);
                float2 dx1 = gWdx.xz / float2(tile2, tile2 * 1.3), dy1 = gWdy.xz / float2(tile2, tile2 * 1.3);
                float4 t0 = matSurf.SampleGrad(wrapAniso, float3(u0, T_WATER), dx0, dy0);
                float4 t1 = matSurf.SampleGrad(wrapAniso, float3(u1, T_WATER), dx1, dy1);
                sl += ((t0.xy * 2 - 1) * (isLake ? 0.085 : 0.095) + (t1.xy * 2 - 1) * (isLake ? 0.060 : 0.072)) * chopFade;
                foamTex = t0.z * 0.6 + t1.z * 0.4;
            } else {
                float4 g = vnoiseD(float3(wp.x * 0.7 + ft * 0.4, ft * 0.5, wp.z * 1.3 - ft * 1.1));
                sl += g.xz * (isLake ? 0.05 : 0.08) * chopFade;
                foamTex = g.w;
            }
            s.n = normalize(float3(-sl.x, 1.0, -sl.y));
            // Deep cold water colour with blue-green subsurface light through thin crests.
            float crest = smoothstep(0.48, 0.88, wv.w) * farAtt;
            float3 deepSea = i.col.rgb * (isLake ? float3(1.25, 1.55, 1.85) : float3(0.55, 0.78, 0.92));
            float3 crestCol = isLake ? float3(0.16, 0.38, 0.48) : float3(0.09, 0.24, 0.28);
            s.albedo = lerp(deepSea, crestCol, crest * (isLake ? 0.58 : 0.82));
            // Windblown whitecaps on steeper swells + animated lapping surge & brash foam at the snow/ice shore.
            float slopeMag = length(sl);
            float whitecap = smoothstep(isLake ? 0.20 : 0.24, isLake ? 0.40 : 0.48, slopeMag + crest * 0.20 + (foamTex - 0.5) * 0.32) * shoreAtt * smoothstep(900, 120, -wp.z);
            float lapWave = 0.5 + 0.5 * sin(shoreD * 3.4 - ft * 2.5 + vnoise(wp * 0.65) * 4.5);
            float shoreBand = (1.0 - smoothstep(0.0, isLake ? 1.15 : 2.6, shoreD));
            float shoreFoam = saturate(shoreBand * (0.52 + 0.55 * lapWave) * (0.50 + 0.85 * foamTex) + (1.0 - smoothstep(0.0, isLake ? 0.28 : 0.45, shoreD)) * 0.75);
            float floeLap = floeMask * (0.45 + 0.55 * foamTex) * (0.65 + 0.35 * sin(ft * 2.1 + wp.x * 1.4));
            float foam = saturate(max(whitecap * (isLake ? 0.55 : 0.80), max(shoreFoam, floeLap)));
            s.foam = foam;
            s.albedo = lerp(s.albedo, float3(0.84, 0.89, 0.94), foam);
            s.n = normalize(lerp(s.n, float3(0, 1, 0), foam * 0.55));
            s.rough = lerp(0.04, 0.68, foam);
            s.wrap = 0.35 * foam;
            s.sss = (isLake ? 0.72 : 0.45) * crest + 0.38 * foam;
            s.sssColor = lerp(float3(0.22, 0.62, 0.72), float3(0.78, 0.88, 0.96), foam);
            if (isLake) s.emit += (crestCol * crest * 0.22 + float3(0.08, 0.18, 0.24) * foam * 0.35);
            s.specMax = 28;
        } else {
            // Lakes and the sea: gentle swells running in toward the shore and crisp wind ripples catching rear
            // horizon ambient & backlight so rippling water reads clearly in night & twilight shore scenes!
            float fp = max(length(gWdx), length(gWdy)) + 1e-4;
            float sc = mini ? 1.5 : 1;
            float2 sl = 0;
            const float4 W[4] = { float4(.12, 1, 6.8, .058), float4(-.38, 1, 4.1, .052), float4(.55, 1, 2.4, .046), float4(-.22, 1, 1.35, .038) };
            const float TAU = 6.2831853;
            [unroll] for (int k = 0; k < 4; k++) {
                float2 d = normalize(W[k].xy); float lam = W[k].z * sc, kk = TAU / lam;
                float ph = kk * dot(d, wp.xz) - sqrt(9.8 * kk) * t * .82 + k * 1.7;
                sl += d * (W[k].w * cos(ph) * saturate(lam / (fp * 5) - .6));
            }
            if (tex) {
                float tile = 1.25 * sc;
                float2 u0 = float2(wp.x / (tile * 2.8), -wp.z / tile) + float2(.018, .032) * t;
                float2 u1 = float2(wp.x / (tile * 2.0), -wp.z / (tile * .75)) + float2(-.024, .042) * t + .37;
                float2 dx0 = float2(gWdx.x / (tile * 2.8), -gWdx.z / tile), dy0 = float2(gWdy.x / (tile * 2.8), -gWdy.z / tile);
                float2 n0 = matSurf.SampleGrad(wrapAniso, float3(u0, T_WATER), dx0, dy0).xy * 2 - 1;
                float2 n1 = matSurf.SampleGrad(wrapAniso, float3(u1, T_WATER), dx0 * 1.36, dy0 * 1.25).xy * 2 - 1;
                sl += (n0 + n1) * .068 * saturate(tile * .30 / (fp * 3.5) - .35);
            } else {
                float4 g = vnoiseD(float3(wp.x * 1.4 + t * .45, t * .55, wp.z * 4.5 - t * 1.25));
                sl += g.xz * .048;
            }
            s.n = normalize(N - float3(sl.x, 0, sl.y) * (mini ? 1.35 : 1.05));
            s.rough = .025;
        }
    } else if (m == 8 || m == 9) { // wood / bark
        s.rough = .8;
        if (tex) {
            // Object space, so the grain and the bark travel with sleds, posts and trees. Bark furrows run up the
            // trunk (the object's y); the miniature's bark is the scaly, carved-looking one.
            float L = m == 8 ? T_WOOD : (mini ? T_BARK_SCALY : T_BARK_FURROW);
            applyTex(s, texObject(L, op + var * 5.7, N, m == 8 ? .9 : .45), L, N, m == 8 ? .8 : .9, m == 8 ? .6 : 1, .4);
        } else {
            float3 ap = abs(N);
            float g = m == 8 ? sin(dot(wp, float3(3, 30, 3)) * (ap.y > .7 ? 0 : 1) + 6 * vnoise(wp * float3(2, 18, 2)))
                             : vnoise(wp * float3(8, 1.5, 8)) * 2 - 1;
            s.albedo *= .78 + .22 * (g * .5 + .5);
            s.n = bumpNormal(N, wp * float3(1, .2, 1), m == 9 ? 30 : 12, m == 9 ? .6 : .15);
        }
    } else if (m == 10) { // needles
        s.albedo *= .75 + .5 * vnoise(wp * 9);
        s.rough = .7; s.wrap = .5; s.sss = .5; s.sssColor = float3(.3, .6, .2) * s.albedo * 3; s.sheen = .3; s.rim = .1;
        s.n = bumpNormal(N, wp, 14, .7);   // dense needles: most micro-facets turn from the light
        if (tex) {   // brightness only, so every set's own needle tint (night blue, frosted, Miniature) is kept
            float3 No = normalize(mul(gObj, N));
            Tex t = triTexN(T_NEEDLES, (op + var * 4.3) * gObjScale / .4, No, gOdx / .4, gOdy / .4, 4, false);
            float3 lw = float3(.2126, .7152, .0722);
            s.albedo *= lerp(1, dot(t.alb, lw) / max(dot(texMean(T_NEEDLES), lw), .02), .9);
        }
    } else if (m == 11 || m == 23 || m == 39 || m == 40) { // stone / rock / cliff / riverbed
        s.rough = .85; s.rim = .1;
        if (tex && m == 39) applyTex(s, texDist(T_ROCK_LEDGE, wp, N, 4, 30, 160), T_ROCK_LEDGE, N, 1, 1, 0);
        else if (tex && m == 40) applyTex(s, texWorld(T_ROCK_BOULDER, wp, N, .9), T_ROCK_BOULDER, N, .3, 0, 0);
        else if (tex) applyTex(s, texObject(m == 11 ? T_ROCK_BOULDER : T_ROCK_LEDGE, op + var * 6.1, N, m == 11 ? 1.2 : 1.6),
                               m == 11 ? T_ROCK_BOULDER : T_ROCK_LEDGE, N, .9, 1, 0);
        if (!tex || m >= 39) {
            s.albedo *= .7 + .45 * fbm3(wp * (m == 11 ? 4 : 1.2));
            if (!tex || m == 40) s.n = bumpNormal(N, wp, m == 11 ? 8 : 2.5, m == 11 ? .3 : .6);
        }
        if (m == 40) { s.rough = .45; s.spec = .04; }   // wet stones
    } else if (m == 12) { // brick (the procedural mortar pattern fades to its average where it would alias)
        s.rough = .85; s.rim = .1;
        if (tex) applyTex(s, texObject(T_BRICK, op, N, 1.1), T_BRICK, N, 1, .8 * kS + .2, .3);
        else {
            float fade = saturate((length(wp - camPos.xyz) - 12) / 22);
            s.albedo *= lerp(brickPattern(wp, N), .9, fade) * (.85 + .3 * vnoise(wp * 13));
        }
    } else if (m == 13 || m == 27) { s.rough = m == 27 ? .25 : .45; s.spec = .6; s.wrap = 0; s.rim = .2; }
    else if (m == 26) { s.rough = .3; s.spec = .9; s.wrap = 0; s.rim = .3; }
    else if (m == 14 || m == 28) { s.rough = m == 28 ? .08 : .25; s.spec = m == 28 ? .5 : .06; s.wrap = .1; s.rim = .4; s.glint = mini && m == 28 ? .5 : 0; }
    else if (m == 15) { s.rough = .05; s.spec = .08; s.wrap = 0; s.rim = 0; }
    else if (m == 16) { s.emit = s.albedo * (4 + i.mat.y); s.albedo *= .2; s.rim = 0; }
    else if (m == 48) { // blinking, sparkling & flashing Christmas bulb
        float3 cell = floor(op * 14.0 + 0.5) + floor(var * 47.0);
        float h = hash13(cell), h2 = hash13(cell + 19.37);
        float t = TIME;
        float pulse;
        if (h2 < 0.42) {
            // Sparkling twinkle: warm glowing core with crisp periodic star-glints.
            float tw = 0.5 + 0.5 * sin(t * (2.6 + h * 4.4) + h * 62.83);
            pulse = 0.45 + 0.45 * tw + 1.55 * pow(tw, 7.0);
        } else if (h2 < 0.78) {
            // Alternating festive blink/flash groups.
            float grp = floor(h * 4.0) * 1.5708;
            float sw = sin(t * (2.2 + (h > 0.5 ? 1.3 : 0.0)) + grp);
            pulse = 0.14 + 1.35 * smoothstep(0.15, 0.48, sw);
        } else {
            // Vertical/helical chase wave along the tree or garland.
            float ch = 0.5 + 0.5 * sin(op.y * 2.8 - t * 3.4 + h * 6.283);
            pulse = 0.22 + 1.25 * pow(ch, 3.0);
        }
        s.emit = s.albedo * (4.2 + i.mat.y) * pulse; s.albedo *= .2; s.rim = 0;
    } else if (m == 46) { // horse coat: sleek short directional equine hair texture with subtle glossy coat sheen
        s.rough = .40; s.spec = .06; s.sheen = .95; s.wrap = .32; s.sss = .32; s.sssColor = float3(1, .86, .72) * s.albedo; s.rim = .55;
        if (tex) {
            applyTex(s, texObject(T_HORSE_COAT, op + var * 2.1, N, .34), T_HORSE_COAT, N, .85, .75, .55);
        } else {
            float strands = vnoise(float3(op.x * 180, op.y * 45, op.z * 180) + var * 10);
            s.albedo *= .92 + .16 * strands;
            s.n = bumpNormal(N, op + var, 90, mini ? .35 : .22);
        }
    } else if (m == 47) { // reindeer & donkey winter pelage: coarse clumped hollow-hair fur texture
        s.rough = .80; s.spec = .025; s.sheen = 1.2; s.wrap = .50; s.sss = .38; s.sssColor = float3(1, .92, .84) * s.albedo; s.rim = .88;
        if (tex) {
            applyTex(s, texObject(T_REINDEER_FUR, op + var * 3.7, N, .38), T_REINDEER_FUR, N, .92, .85, .45);
        } else {
            float strands = vnoise(float3(op.x * 120, op.y * 30, op.z * 120) + var * 10);
            s.albedo *= .84 + .28 * strands;
            s.n = bumpNormal(N, op + var, 55, mini ? .35 : .24);
        }
    } else if (m == 49) { // generalized real animal hair (horse mane & tail): anisotropic strands along setStrand's direction
        float3 Tb = normalize(i.flow.xyz * 2 - 1 + 1e-5);
        float3 T = mul(Tb, gObj); T = normalize(T - N * dot(T, N) + 1e-5);
        float3 Bw = normalize(cross(N, T) + 1e-5);
        float clump = vnoise(float3(dot(op, Bw) * 75, dot(op, T) * 8, var * 11 + 1.7));
        float fine  = vnoise(float3(dot(op, Bw) * 280, dot(op, T) * 18, var * 17 + 3.1));
        float strands = clump * .55 + fine * .45;
        s.albedo *= .62 + .76 * strands;
        s.n = normalize(N + Bw * (clump - .5) * .42);
        s.hairT = normalize(T + N * ((clump - .5) * .12 + (fine - .5) * .08));
        s.aniso = .65 + .7 * fine;
        s.rough = .42; s.spec = .03; s.wrap = .32; s.sheen = .2; s.rim = .28;
    } else if (m == 50) { // dense crimped winter sheep fleece (layer 28)
        s.rough = .90; s.spec = .018; s.sheen = 1.35; s.wrap = .58;
        s.sss = .52; s.sssColor = float3(1.0, .94, .84) * s.albedo; s.rim = .95;
        if (tex) {
            applyTex(s, texObject(T_SHEEP_WOOL, op + var * 2.9, N, .19), T_SHEEP_WOOL, N, .95, .90, .45);
        } else {
            float wool = vnoise(op * 65 + var * 7) * .65 + vnoise(op * 150) * .35;
            s.albedo *= .86 + .24 * wool;
            s.n = bumpNormal(N, op + var, 75, .38);
        }
    } else if (m == 51) { // photorealistic wide-plank workshop hardwood floor (layer 29)
        s.rough = .46; s.spec = .045; s.wrap = .14; s.rim = .12;
        if (tex) {
            applyTex(s, texWorld(T_WORKSHOP_FLOOR, wp, N, 1.65), T_WORKSHOP_FLOOR, N, .95, .92, .75);
        } else {
            s.albedo *= .88 + .22 * vnoise(wp * float3(8, 1, 1.2));
            s.n = bumpNormal(N, wp * float3(8, 1, 1), 16, .25);
        }
    } else if (m == 52) { // hand-troweled rustic cottage workshop plaster wall (layer 30)
        s.rough = .86; s.spec = .02; s.wrap = .24; s.rim = .08;
        if (tex) {
            applyTex(s, texWorld(T_WORKSHOP_WALL, wp, N, 1.85), T_WORKSHOP_WALL, N, .92, .95, .55);
        } else {
            s.albedo *= .90 + .16 * fbm3(wp * 2.4);
            s.n = bumpNormal(N, wp, 14, .25);
        }
    } else if (m == 53) { // seasoned oak carpenter workbench & wainscot planks (layer 31)
        s.rough = .48; s.spec = .045; s.wrap = .16; s.rim = .18;
        if (tex) {
            applyTex(s, texObject(T_BENCH_WOOD, op + var * 3.7, N, 1.15), T_BENCH_WOOD, N, .95, .92, .70);
        } else {
            s.albedo *= .85 + .25 * vnoise(op * float3(2, 12, 12));
            s.n = bumpNormal(N, op, 22, .25);
        }
    } else if (m == 54) { // dressed cut-limestone ashlar masonry (layer 32)
        s.rough = .82; s.spec = .028; s.wrap = .14; s.rim = .10;
        if (tex) {
            applyTex(s, texObject(T_LIMESTONE_ASHLAR, op, N, 1.55), T_LIMESTONE_ASHLAR, N, .92, .90, .50);
        } else {
            s.albedo *= .90 + .16 * fbm3(wp * 3.5);
            s.n = bumpNormal(N, wp, 14, .18);
        }
    } else if (m == 55) { // coursed alpine Rundle stone quarry masonry (layer 33)
        s.rough = .84; s.spec = .032; s.wrap = .12; s.rim = .12;
        if (tex) {
            applyTex(s, texObject(T_RUNDLE_STONE, op, N, 1.45), T_RUNDLE_STONE, N, .95, .95, .55);
        } else {
            s.albedo *= .78 + .35 * fbm3(wp * 4.5);
            s.n = bumpNormal(N, wp, 16, .35);
        }
    } else if (m == 56) { // Victorian lacquered crimson wood & embossed gold-leaf filigree sleigh panels (layer 34)
        s.rough = .22; s.spec = .065; s.wrap = .12; s.rim = .38;
        if (tex) {
            Tex t = texObject(T_SLEIGH_LACQUER, op, N, .72);
            // Preserve the true crimson-lacquer & 24k gold filigree albedo directly, gently tinted by paint!
            float goldMask = saturate((t.alb.g - t.alb.b * 1.4) * 2.2);
            s.albedo = lerp(t.alb * i.col.rgb * 2.1, t.alb * 1.25, goldMask);
            s.rough = lerp(t.rough, .14, goldMask);
            s.spec = lerp(.065, .88, goldMask);
            s.n = normalize(lerp(N, t.n, .85));
        } else {
            s.albedo *= .90 + .16 * vnoise(op * 18);
            s.n = bumpNormal(N, op, 22, .16);
        }
    } else if (m == 57) { // photorealistic holiday gift wrapping paper with metallic gold foil motifs (layer 35)
        s.rough = .52; s.spec = .045; s.wrap = .18; s.rim = .18;
        if (tex) {
            Tex t = texObject(T_GIFT_WRAP, op + var * 1.7, N, .42);
            float foil = saturate((.45 - t.rough) * 3.5);
            s.albedo = lerp(i.col.rgb * (t.alb / max(texMean(T_GIFT_WRAP), .02)), float3(.96, .80, .34), foil * .72);
            s.rough = lerp(t.rough, .16, foil);
            s.spec = lerp(.045, .82, foil);
            s.n = normalize(lerp(N, t.n, .70));
        } else {
            s.albedo *= .92 + .14 * vnoise(op * 24);
        }
    }
    else if (m == 17) { // fire
        float f = vnoise(float3(op.x * 6, op.y * 6 - TIME * 4, op.z * 6 + TIME));
        s.emit = s.albedo * (3 + 3 * f) * (1 + i.mat.y); s.albedo = 0;
    } else if (m == 18) { s.rough = .5; s.spec = .05; s.sheen = .6; s.n = bumpNormal(N, op * float3(1, .2, 1), 200, .25); }
    else if (m == 42) { // realistic hair (Claudia): strands and clumps along the strand direction, glossy
        float3 Tb = normalize(i.flow.xyz * 2 - 1 + 1e-5);                 // bind space (setStrand)
        float3 T = mul(Tb, gObj); T = normalize(T - N * dot(T, N) + 1e-5);
        // Her strands fall from the crown (characters.cpp realHead: face frame (0, 13.4, -1.8) cm), so the azimuth
        // round it is constant along each strand: it is the across-strand coordinate (metres at 10 cm), the distance
        // from the crown the along one. Its screen footprint is taken analytically (no ddx inside this branch); the
        // patterns fade to their mean where they would be finer than a pixel instead of aliasing.
        float2 rc = op.xz - float2(0, .0392); float rl = max(length(rc), .004);
        float across = atan2(rc.x, rc.y) * .1, along = length(op - float3(0, 1.8207, .0392));
        float fw = (length(gOdx.xz) + length(gOdy.xz)) / gObjScale / rl * .1;
        float fineK = saturate(1.5 - fw * 520 * 2), clumpK = saturate(1.5 - fw * 110 * 2);
        float clump = lerp(.5, vnoise(float3(across * 110, along * 6, 2.3)), clumpK), fine = lerp(.5, vnoise(float3(across * 520, along * 22, 1.7)), fineK);
        float strands = clump * .55 + fine * .45;
        s.albedo *= .5 + strands;
        float3 Bw = normalize(cross(N, T) + 1e-5);
        s.n = normalize(N + Bw * (clump - .5) * .5);
        s.hairT = normalize(T + N * ((clump - .5) * .12 + (fine - .5) * .1));   // each clump's highlight sits a little higher or lower
        s.aniso = .6 + .8 * fine;
        s.rough = .45; s.spec = .02; s.wrap = .3; s.sheen = .1; s.rim = .2;
    } else if (m == 43) { // realistic skin (Claudia's face): subsurface glow, fine pores, a dewy sheen; the same in both styles
        s.rough = .38; s.spec = .028; s.wrap = .3; s.sss = 1; s.sssColor = float3(1, .4, .3) * s.albedo; s.rim = .3;
        s.n = bumpNormal(N, op + var, 650, .03);
        float3 q = (op - float3(0, 1.6492, .0622)) / .012796;   // her face frame (characters.cpp kFaceO, kFaceK)
        if (q.z > 1 && q.y > -11 && q.y < 4.5 && abs(q.x) < 8) {
            float4 f = claudiaFace(s.albedo, q, max(length(gOdx), length(gOdy)) / gObjScale / .012796);
            s.albedo = f.rgb; s.rough = lerp(s.rough, .28, f.a);
        }
    }
    else if (m == 19) { // leather
        s.rough = .55; s.spec = .05; s.rim = .2;
        if (tex) applyTex(s, texObject(T_LEATHER, op + var * 1.7, N, .22), T_LEATHER, N, .5, .6, .5);
    } else if (m == 20) { // paint (painted boards: doors, signs, facades)
        s.rough = .5; s.spec = .05;
        if (tex) applyTex(s, texObject(T_WOOD_PAINT, op + var * 2.9, N, 1.4), T_WOOD_PAINT, N, .6 * kS, .5 * kS, .3);
        else if (mini) s.n = bumpNormal(N, wp, 60, .15);
    } else if (m == 21) { // cotton wool
        s.rough = .95; s.sheen = 1.0; s.wrap = .5; s.sss = .5; s.sssColor = float3(1, 1, 1) * .5;
        if (tex) applyTex(s, texObject(T_COTTON, op + var * 3.3, N, .14), T_COTTON, N, .6, .9, 0);
        else s.n = bumpNormal(N, op, 90, .4);
    }
    else if (m == 37) { // sand: river sand with wind ripples
        s.rough = .9; s.spec = .02; s.wrap = .2; s.rim = .1;
        if (tex) {
            applyTex(s, texDist(T_SAND, wp, N, 1.6, 15, 80), T_SAND, N, .8, .25, 0);
            applyTex(s, texWorld(T_DUNE, wp, N, 3.2), T_DUNE, N, .35, .15 * kS, 0);
        } else { s.albedo *= .7 + .45 * fbm3(wp * 4); s.n = bumpNormal(N, wp, 8, .3); }
    } else if (m == 38) { // paving: asphalt, sidewalks, squares
        s.rough = .8; s.spec = .03; s.wrap = .15; s.rim = .1;
        if (tex) applyTex(s, texDist(T_ASPHALT, wp, N, 2.2, 15, 70), T_ASPHALT, N, .9, .6, .6);
        else { s.albedo *= .75 + .4 * fbm3(wp * 4); s.n = bumpNormal(N, wp, 8, .25); }
    }
    else if (m == 22) { // lit window
        float2 uv = abs(N.x) > abs(N.z) ? wp.zy : wp.xy;
        float glow = .75 + .25 * vnoise(float3(uv * 3, var * 7));
        s.emit = s.albedo * 2.6 * glow * (1 + i.mat.y); s.albedo *= .1; s.rough = .1; s.spec = .3;
    } else if (m == 24) { s.rough = .85; s.sheen = .9; s.wrap = .4; s.n = bumpNormal(N, op, 60, .3); s.rim = .7; }
    else if (m == 25) { s.rough = .6; s.albedo *= .85 + .3 * vnoise(op * 30); }
    else if (m == 29) { // roof: tiles in rows along the ridge on top (CC0 scan; object space, so they follow the
        // slope); seen from below (eaves, soffits, open shelters) it is the boarding under the tiles
        s.rough = .8;
        if (tex) {
            float L = N.y > .2 ? T_ROOF : T_WOOD;
            applyTex(s, texObject(L, op + var * 2.3, N, N.y > .2 ? 3.6 : .9), L, N, .7, .7 * kS + .2, .3);
        } else s.n = bumpNormal(N, wp, 5, .3);
    } else if (m == 41) { // plaster: rendered, painted masonry (stucco facades)
        s.rough = .85; s.spec = .03; s.rim = .1;
        if (tex) applyTex(s, texObject(T_PLASTER, op + var * 4.3, N, 2.2), T_PLASTER, N, .8, .5 * kS + .2, .3);
        else s.n = bumpNormal(N, op, 25, mini ? .15 : .06);
    } else if (m == 31) { // sandstone: horizontal strata, cross-bedding and weathering streaks
        // On far walls the strata pinch out into lenses and the streaks widen, or the two cross into a regular plaid.
        float far = saturate((length(wp - camPos.xyz) - 120) / 300);
        float warp = 3 * vnoise(wp * float3(.012, .03, .012));
        float lens = lerp(1, saturate(.2 + 1.2 * vnoise(wp * float3(.008, .05, .008))), far);
        float band = .5 + .5 * sin(wp.y * .5 + warp) * sin(wp.y * .13 + 1.7 * warp) * lens;
        float streak = lerp(vnoise(float3(wp.x * .35, wp.y * .02, wp.z * .35)), vnoise(float3(wp.x * .045, wp.y * .008, wp.z * .045)), far);
        s.albedo *= (.62 + .55 * band) * (.8 + .35 * streak) * (.85 + .3 * vnoise(wp * 1.7));
        s.rough = .92; s.spec = .02; s.wrap = .2; s.rim = .1;
        s.n = bumpNormal(N, wp * float3(.6, 2.2, .6), .9, .55);
        // Bedding planes, cracks and weathered ledges (CC0 layered-rock scan): 6 m near, 48 m far.
        if (tex) applyTex(s, texDist(T_ROCK_STRATA, wp, N, 6, 60, 260), T_ROCK_STRATA, N, .85, .9, 0);
    } else if (m == 32) { // snow dusting with dark scrub showing through
        float d = length(wp - camPos.xyz);
        float f = mini ? 1.1 : .55;
        float sp = vnoise(wp * f) * .6 + vnoise(wp * f * 3.1) * .4;
        float snowy = smoothstep(.42, .58, sp + (N.y - .8) * .8);
        float3 scrub = float3(.035, .03, .025) * (.7 + .6 * vnoise(wp * 2.3));
        s.albedo = lerp(scrub, i.col.rgb, lerp(snowy, .55, saturate(d / 2500)));
        s.rough = .85; s.wrap = .3; s.rim = .1; s.glint = snowy * .5;
        s.n = bumpNormal(N, wp, .7, .35);
    } else if (m == 33) { // salt crust: Voronoi plates whose rims catch the light
        float2 p = wp.xz * (mini ? 1.1 : .75);
        float2 ip = floor(p), fp = frac(p); float d1 = 9, d2 = 9;
        [unroll] for (int j = -1; j <= 1; j++) [unroll] for (int k = -1; k <= 1; k++) {
            float2 g = float2(k, j), h = float2(hash12(ip + g), hash12(ip + g + 17.31));
            float2 r = g + h - fp; float dd = dot(r, r);
            if (dd < d1) { d2 = d1; d1 = dd; } else if (dd < d2) d2 = dd;
        }
        float dist = length(wp - camPos.xyz);
        float rim = (1 - smoothstep(0, .07, sqrt(d2) - sqrt(d1))) * saturate(1 - dist / 90);
        s.albedo = i.col.rgb * (.86 + .1 * vnoise(wp * 3) + .22 * rim);
        s.rough = .8; s.wrap = .3; s.glint = .4 + rim; s.rim = .1;
        s.n = normalize(N + float3(0, 0, 0) + bumpNormal(N, wp, 6, .12) * .5);
    } else if (m == 34) { // canyon rock (Yellowstone rhyolite): vertical streaks and flutes, snow caught on every ledge
        float dist = length(wp - camPos.xyz), fine = saturate(1.6 - dist / 700);
        float streak = vnoise(float3(wp.x * .16, wp.y * .011, wp.z * .16)) * .65 + vnoise(float3(wp.x * .55, wp.y * .03, wp.z * .55)) * .35;
        float mottle = fbm3(wp * .045);
        s.albedo *= (.62 + .62 * streak) * (.78 + .44 * mottle);
        float3 nb = bumpNormal(N, wp * float3(.12, .02, .12), 1, .9);
        s.n = bumpNormal(nb, wp * float3(.6, .09, .6), 1, .45 * fine + .15);
        if (tex) {   // fractured ledge rock (CC0 scan) at 9 m near, 72 m far
            Tex t = texDist(T_ROCK_LEDGE, wp, N, 9, 120, 600);
            s.albedo *= lerp(1, t.alb / max(texMean(T_ROCK_LEDGE), .02), .8);
            s.n = normalize(s.n + (t.n - N) * .9);
        }
        // Snow lies in thin streaks down the gullies and along the ledges, but not where the falls' spray soaks the
        // rock (setRockWet): that is dark and glistens.
        float wet = i.wkind.x < .5 ? saturate(i.flow.y) : 0;
        float lie = vnoise(float3(wp.x * 1.4, wp.y * .35, wp.z * 1.4)) * .55 + vnoise(wp * 3.7) * .45 * fine + .22 * (1 - fine);
        float up = nb.y * .65 + s.n.y * .35 + .42 * (lie - .5);
        float snowy = smoothstep(.6, .7, up) * (1 - wet);
        s.albedo = lerp(s.albedo * (1 - .35 * wet), float3(.86, .89, .95), snowy);
        s.rough = lerp(.9, .38, wet); s.spec = lerp(.02, .05, wet); s.wrap = .12; s.rim = .1; s.glint = snowy * .3;
    } else if (m == 35) { // falling water
        if (i.wkind.x > 1.5) {
            // The curtain (plungeFalls). Water leaves the brink at ~1.8 m/s and accelerates (v^2 = v0^2 + 2 g s):
            // a smooth green tongue over the lip breaks within a few metres into white strands and clumps that
            // stretch as they speed up; the edges fray, and where the veil thins the rock behind shows through.
            float u = clamp(i.flow.x * 2 - 1, -1, 1), v = saturate(i.flow.y), aer = saturate(i.flow.z), Hh = max(i.wkind.y, 1);
            float fall = v * Hh, v0 = 1.8;   // metres below the brink (the curtain sits in merged world-space geometry)
            float spd = sqrt(v0 * v0 + 2 * 9.81 * fall), tf = (spd - v0) / 9.81, k = mini ? .55 : .9;
            float3 A = fallsLayer(op.x, tf, spd, k, 16, 0, tex), B = fallsLayer(op.x, tf, spd, k * 1.9, 6.5, .37, tex),
                   C = fallsLayer(op.x, tf, spd, k * .35, 38, .71, tex);
            float dens = saturate(A.z * .6 + B.z * .5 - .05) * (.55 + .7 * C.z);
            float glassy = 1 - smoothstep(0, .07, v);
            float white = smoothstep(.015, .22, v) * (.75 + .25 * aer);
            float edge = smoothstep(1.02, .72, abs(u) + .18 * (C.z - .5));
            float cover = saturate(lerp(dens * 1.5 + .25, 1, glassy) + white * .3) * edge;
            // As the photographs: the tongue is bottle green, white streaks begin right at the brink, and below
            // it the curtain is white water, its strands only shading it.
            float streaks = smoothstep(.45, .85, dens) * smoothstep(.005, .05, v);
            float3 water = lerp(float3(.06, .15, .09), float3(.9, .93, .95) * (.8 + .2 * A.z), max(white * saturate(dens * 1.2 + .45), streaks * .7));
            s.albedo = lerp(i.col.rgb, water, cover);
            float2 nxy = A.xy * .6 + B.xy * .4;
            s.n = normalize(N + (gObj[0] * nxy.x + gObj[1] * nxy.y) * .55 * (1 - glassy));
            s.rough = lerp(.06, .6, white); s.spec = .02; s.wrap = .5; s.sss = .7 * white * cover; s.sssColor = float3(.6, .8, .85);
            s.rim = .3 * cover; s.glint = .3 * white * cover; s.foam = white * cover; s.specMax = 25;
        } else {
            float f = vnoise(float3(wp.x * .9, wp.y * .05 + TIME * 1.6, wp.z * .9)) * .6 + vnoise(float3(wp.x * 3.1, wp.y * .17 + TIME * 3.2, wp.z * 3.1)) * .4;
            s.albedo = lerp(float3(.42, .6, .55), float3(.96, .98, 1), smoothstep(.28, .62, f)) * i.col.rgb;
            s.emit = s.albedo * .12; s.rough = .5; s.spec = .03; s.wrap = .6; s.rim = .2; s.sss = .4; s.sssColor = float3(.6, .9, .85);
        }
    } else if (m == 36) { // distant conifer canopy speckled with snow
        float dist = length(wp - camPos.xyz), fine = saturate(1.5 - dist / 2500);
        float sp = vnoise(wp * .09) * .55 + vnoise(wp * .37) * .45 * fine + .45 * (1 - fine) * .5;
        float snowy = smoothstep(.62, .78, sp + (N.y - .9) * .8) * lerp(.3, .8, fine);
        float3 canopy = i.col.rgb * (.65 + .55 * vnoise(wp * .21));
        s.albedo = lerp(canopy, float3(.82, .86, .93), snowy * .75);
        s.rough = .85; s.wrap = .35; s.rim = .05;
        s.n = bumpNormal(N, wp, .25, .45);
    }
    if (i.mat.y > 0 && m != 7 && m != 16 && m != 17 && m != 22 && m != 48) s.emit += s.albedo * i.mat.y;
    // Miniature: everything is a hand-made object - a touch more texture.
    if (mini && m != 6 && m != 7 && m != 15 && m != 16 && m != 17 && m != 42 && m != 43 && m != 44 && m != 48 && m != 49) s.albedo *= .97 + .06 * vnoise(op * 25 + var);
    return s;
}

bool keepsFarRelief(float m) { return m == 34 || m == 36 || m == 39 || (TEX_ON && m == 31); }  // landscape rock, distant forest

// High-fidelity environment & point-light specular reflections for glossy architectural glass, ornaments,
// lacquered sleighs, polished metals, waxed workshop floorboards, and wet town streets.
float3 envReflectHigh(float3 wp, float3 R, float rough, float sh) {
    float up = R.y;
    float3 env = lerp(skyHorizon.rgb, skyZenith.rgb, pow(saturate(up), 0.55));
    env = lerp(env, skyHaze.rgb, saturate(1.0 - abs(up) * 6.0) * 0.5);
    if (up < 0.0) env = lerp(skyHaze.rgb * 0.75, groundAmb.rgb * 0.85, saturate(-up * 3.5));
    if (skySunCol.w > 0.0 && up > 0.0) {
        env += skyAurora.rgb * skySunCol.w * 0.22 * smoothstep(0.02, 0.35, up) * exp(-up * 2.2);
    }
    float3 sd = normalize(skySunDir.xyz);
    float specExp = lerp(240.0, 14.0, saturate(rough));
    env += skySunCol.rgb * pow(saturate(dot(R, sd)), specExp) * (1.2 - 0.85 * saturate(rough)) * sh;
    int nlights = (int)counts.x;
#ifndef __spirv__
    const bool listed = drawLightCount.x != 0xffffffffu;
    int nloop = min(listed ? min((int)drawLightCount.x, nlights) : nlights, 16);
#else
    int nloop = min(nlights, 16);
#endif
    float lExp = lerp(180.0, 12.0, saturate(rough));
    float lGain = lerp(0.55, 0.08, saturate(rough));
    [loop] for (int j = 0; j < nloop; j++) {
#ifndef __spirv__
        int i = listed ? (int)drawLight[j].x : j;
#else
        int i = j;
#endif
        float3 d = lightPos[i].xyz - wp;
        float dist = length(d);
        float rad = lightPos[i].w;
        if (dist > rad || dist < 1e-3) continue;
        float att = saturate(1.0 - dist / rad);
        att *= att;
        env += lightCol[i].rgb * att * pow(saturate(dot(R, d / dist)), lExp) * lGain;
    }
    return env;
}

float4 shadeSurface(PSIn i, bool front) {
    float3 V = normalize(camPos.xyz - i.wpos);
    Surf s = material(i, V);
    float3 Ng = normalize(i.nrm);
    // Two-sided surfaces: flip toward the viewer only when the normal faces away (winding is not
    // reliable across all generated meshes, so SV_IsFrontFace alone is not trusted).
    if (!front && dot(Ng, V) < 0) { Ng = -Ng; s.n = -s.n; }
    // Grazing views of bumpy ground: fade the micro-normal toward the true normal and keep it facing
    // the camera, otherwise tilted bumps turn into crisp dark crescents ("dashes") across the snow.
    float ngv = dot(Ng, V);
    bool isOcean = i.mat.x == 7 && i.wkind.x > 2.5;
    float graze = saturate(ngv * 4 + .15) * saturate(1.4 - length(i.wpos - camPos.xyz) / 60);
    if (keepsFarRelief(i.mat.x)) graze = saturate(ngv * 4 + .15);  // landscape-scale relief keeps its detail at distance
    if (isOcean) graze = 1.0;  // ocean waves self-antialias by wavelength/footprint out to the horizon
    s.n = normalize(lerp(Ng, s.n, graze) + Ng * 1e-4);
    float nvb = dot(s.n, V);
    if (ngv > 0 && nvb < .08) s.n = normalize(s.n + V * (.08 - nvb));
    float sh = shadowAt(i.wpos, Ng);
    float m = i.mat.x;
    bool highQ = gQualityTier == 2;
    float3 col;
    if (m == 6 || m == 7) {
        // Ice / water: reflection + body colour.
        float3 N = s.n; float nv = saturate(dot(N, V));
        float lumIce = dot(i.col.rgb, float3(.2126, .7152, .0722));
        bool clearIce = (m == 6 && lumIce > 0.22);
        float fres = 0.02 + 0.98 * pow(1 - nv, clearIce ? 3.8 : 5.0);
        if (m == 6) fres = max(fres, clearIce ? 0.42 : 0.22);
        bool river = m == 7 && i.wkind.x > .5 && i.wkind.x < 1.5;
        bool ocean = m == 7 && i.wkind.x > 2.5;
        float3 refl;
        if (lensP.w > .5 && fogParams.w < .5) {
            float2 bend = m == 7 ? (river ? N.xz * .035 : ocean ? float2(N.x * .028, N.z * .085) : float2(N.x * .022, N.z * .095)) : N.xz * .005;
            float2 uv = saturate(i.pos.xy * screen.zw + bend);
            float mip = highQ ? (m == 6 ? saturate(s.rough) * (clearIce ? 2.4 : 5.0) : ocean ? 0.3 : 0.0) : (m == 6 ? (clearIce ? 0.45 : 0.8) : ocean ? 0.4 : 0.0);
            refl = reflectionTex.SampleLevel(linearClamp, uv, mip).rgb;
        } else {
            float3 r = reflect(-V, N); refl = lerp(skyHorizon.rgb, skyZenith.rgb, saturate(r.y * 2)) * 1.2;
            // A river down a gorge mirrors the walls above it, and the sky only in a narrow strip.
            if (river) refl = lerp(groundAmb.rgb * 1.3 + skyAmb.rgb * .2, refl, saturate(r.y * 2.5 - .45));
        }
        fres *= 1 - s.foam;   // foam does not mirror
        float3 body = lightSurface(s, i.wpos, V, sh);
        if (m == 7 && ocean) {
            float fw = (0.04 + 0.92 * pow(1 - nv, 4.2)) * (1 - s.foam);
            col = lerp(body, refl, saturate(fw * 0.92));
        } else if (m == 7 && !river) {
            // Lake water: mirror reflection plus rear-ambient ripple crest sheen so night/twilight ripples read clearly!
            float fw = (0.04 + 0.96 * pow(1 - nv, 3.8)) * (1 - s.foam);
            float ripSlope = saturate(length(N.xz) * 6.5);
            float rearRim = saturate(N.z * 3.2 + 0.35) * ripSlope;
            float3 deep = s.albedo * (skyAmb.rgb * .75 + groundAmb.rgb * .25 + i.mat.y * .65)
                        + (skyHorizon.rgb * 1.35 + skyAmb.rgb * .85) * rearRim * .55 + s.emit;
            col = lerp(deep, refl + skyHorizon.rgb * rearRim * .42, saturate(fw * 0.92));
        } else if (clearIce) {
            col = lerp(body * 0.84, refl, saturate(fres * 0.80));
        } else col = lerp(body, refl, fres * (m == 7 ? .95 : .65));
        float3 L = normalize(sunDir.xyz), H = normalize(L + V);
        col += sunColor.rgb * pow(saturate(dot(N, H)), ocean ? 220 : (m == 7 && !river ? 140 : 400)) * (ocean ? 1.8 : 2.0) * sh * (1 - s.foam);
    } else {
        col = lightSurface(s, i.wpos, V, sh);
        if (highQ && fogParams.w < .5) {
            float3 N = s.n;
            float nv = saturate(dot(N, V));
            float3 R = reflect(-V, N);
            if (m == 51 && Ng.y > 0.8 && i.wpos.y < 0.25) {
                // Seasoned waxed honey-pine floorboards (Santa's Workshop): soft roughness-filtered planar + hearth reflection.
                float fresW = 0.14 + 0.36 * pow(1.0 - nv, 3.2);
                float3 reflW = envReflectHigh(i.wpos, R, 0.32, sh);
                if (lensP.w > 0.5) {
                    float2 uv = saturate(i.pos.xy * screen.zw + N.xz * 0.014);
                    reflW = lerp(reflW * 0.25, reflectionTex.SampleLevel(linearClamp, uv, 1.5).rgb, 0.90);
                }
                col = lerp(col, reflW * float3(1.06, 0.92, 0.76), saturate(fresW * 0.88));
            } else if (m == 38 && Ng.y > 0.8) {
                // Wet / frosted town asphalt & stone paving (Banff Ave, Market, Trempealeau Main St): damp winter street reflections.
                float fresP = 0.11 + 0.42 * pow(1.0 - nv, 3.2);
                float3 reflP = envReflectHigh(i.wpos, R, 0.38, sh);
                if (lensP.w > 0.5 && abs(i.wpos.y - fogParams.z) < 0.45) {
                    float2 uv = saturate(i.pos.xy * screen.zw + N.xz * 0.018);
                    reflP = reflectionTex.SampleLevel(linearClamp, uv, 1.4).rgb;
                }
                col = lerp(col, reflP, saturate(fresP * 0.85));
            } else if (m == 13 || m == 14 || m == 15 || m == 22 || m == 26 || m == 27 || m == 28 || m == 56) {
                // Blown-glass ornaments, window panes, sleigh lacquer, gold & polished steel: crisp Fresnel reflections.
                float f0 = (m == 26 || m == 27 || m == 13) ? 0.35 : (m == 22 ? 0.08 : 0.05);
                float fresG = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0);
                float3 envG = envReflectHigh(i.wpos, R, s.rough, sh);
                if (m == 26) envG *= float3(1.05, 0.86, 0.48); // gold tint
                col += envG * fresG * saturate(1.0 - s.rough * 0.85) * (m == 22 ? 0.45 : 0.55);
            }
        }
    }
    col = fogApply(col, i.wpos);
    float depth = length(i.wpos - camPos.xyz);
    return float4(col, depth);
}

float4 evalMesh(PSIn i, bool front) {
    if (i.col.a < .999) {
        // Ordered dither for fades of whole objects (no sorting needed).
        float d = hash12(floor(i.pos.xy));
        clip(i.col.a - d);
    }
    float4 c = shadeSurface(i, front);
    // Keep the half-float HDR target finite: a sharp glint can pass 65504, and an Inf turns into NaN in the
    // bloom and spreads. (Bit test, because the compiler may fold x != x away.)
    bool3 bad = (asuint(c.rgb) & 0x7f800000) == 0x7f800000;
    c.rgb = bad ? 0 : clamp(c.rgb, 0, 30000);
    // Foreground actor wipe pass (counts.y > 0.5): output coverage alpha = 1.0 for 4x MSAA matte resolve.
    if (counts.y > 0.5) c.a = 1.0;
    return c;
}

float4 PS_Mesh(PSIn i, bool front : SV_IsFrontFace) : SV_Target {
#ifdef __spirv__
    gQualityTier = (int)round(QUALITY);
#else
    gQualityTier = 1;
#endif
    return evalMesh(i, front);
}

#ifndef __spirv__
float4 PS_MeshLow(PSIn i, bool front : SV_IsFrontFace) : SV_Target {
    gQualityTier = 0;
    return evalMesh(i, front);
}

float4 PS_MeshHigh(PSIn i, bool front : SV_IsFrontFace) : SV_Target {
    gQualityTier = 2;
    return evalMesh(i, front);
}
#endif

// Depth pre-pass for dithered (fading) instances: same coverage as PS_Mesh.
void PS_DepthClip(PSIn i) {
    if (i.mat.x == 44) clip(photoTreeAt(i.opos).a - .5);
    clip(i.col.a - hash12(floor(i.pos.xy)));
}

// ------------------------------------------------------------------ sky
struct SkyOut { float4 pos : SV_Position; float2 ndc : NDC; };
SkyOut VS_Sky(uint id : SV_VertexID) {
    SkyOut o; float2 p = float2((id << 1) & 2, id & 2); o.ndc = p * float2(2, -2) + float2(-1, 1);
    o.pos = float4(o.ndc, 0, 1); return o;
}

float3 skyColor(float3 d) {
    float up = d.y;
    float3 col = lerp(skyHorizon.rgb, skyZenith.rgb, pow(saturate(up), 0.55));
    col = lerp(col, skyHaze.rgb, saturate(1 - abs(up) * 7) * .55);
    if (up < 0) col = lerp(skyHaze.rgb, groundAmb.rgb * .8, saturate(-up * 4));
    // Sun / moon.
    float3 sd = normalize(skySunDir.xyz);
    float cs = dot(d, sd);
    col += skySunCol.rgb * skyHorizon.w * pow(saturate(cs), 18) * 1.2;
    col += skySunCol.rgb * smoothstep(1 - skyZenith.w * .02, 1 - skyZenith.w * .015, cs) * 8;
    col += skySunCol.rgb * pow(saturate(cs), 4) * skyHorizon.w * .25;
    if (skyHaze.w > 0) {
        float3 md = normalize(skyMoonDir.xyz); float cm = dot(d, md);
        float disc = smoothstep(.99955, .9997, cm);
        float3 mcol = float3(1, .97, .9) * (0.75 + 0.25 * vnoise(d * 900));
        col = lerp(col, mcol * 2.2, disc * skyHaze.w);
        col += float3(.5, .6, .8) * pow(saturate(cm), 200) * .25 * skyHaze.w;
    }
    // Stars.
    if (skySunDir.w > 0 && up > 0) {
        float3 sp = d * 420; float3 c = floor(sp); float h = hash13(c);
        float3 f = frac(sp) - .5; float r = length(f);
        float star = step(.985, h) * smoothstep(.22, .0, r) * (0.6 + 0.4 * sin(TIME * (2 + h * 5) + h * 40));
        col += star * skySunDir.w * lerp(float3(.8, .85, 1), float3(1, .9, .7), hash13(c + 2)) * 2.5 * saturate(up * 5);
    }
    // Aurora Borealis: physically-inspired volumetric vertical-ray folded curtains (studies/r1/s14/aurora-study.md).
    if (skySunCol.w > 0 && up > 0.015) {
        float at = FTIME;
        float3 acc = 0;
        float horizFade = smoothstep(0.02, 0.14, up);
        int aSteps = QUALITY < 0.5 ? 8 : (QUALITY > 1.5 ? 32 : 24);
        [loop] for (int k = 0; k < aSteps; k++) {
            float u = (k + 0.5) / float(aSteps);
            // Altitude projection: evaluating the same 2D meandering ribbon across rising altitude slices z produces
            // true perspective-foreshortened vertical curtains sweeping cleanly toward the magnetic zenith.
            float zAlt = 1.0 + u * 1.45;
            float2 q = d.xz * (zAlt / (up + 0.085));
            // Slow macro meander + travelling ripple waves along 3 curved magnetic draperies.
            float warp1 = 0.38 * sin(q.x * 0.62 + at * 0.065) + 0.22 * sin(q.x * 1.45 - at * 0.11)
                        + 0.26 * (fbm2(float2(q.x * 0.42 + at * 0.022, q.y * 0.25)) - 0.5);
            float warp2 = 0.45 * sin(q.x * 0.52 - at * 0.055 + 1.9) + 0.24 * cos(q.x * 1.18 + at * 0.095)
                        + 0.28 * (fbm2(float2(q.x * 0.36 - at * 0.018 + 3.1, q.y * 0.22)) - 0.5);
            float warp3 = 0.32 * sin(q.x * 0.85 + at * 0.045 + 4.2);

            float d1 = abs(q.y + 3.45 + warp1 * 1.55);
            float d2 = abs(q.y + 5.20 + warp2 * 1.85);
            float d3 = abs(q.y + 2.15 + warp3 * 1.25);

            float c1 = exp(-d1 * d1 * 4.0);
            float c2 = exp(-d2 * d2 * 3.0) * 0.80;
            float c3 = exp(-d3 * d3 * 4.4) * 0.68;

            // Fine vertical magnetic striations ("picket-fence" rays) shimmering laterally along each fold.
            float arc1 = q.x * 3.2 + warp1 * 2.1;
            float arc2 = q.x * 2.7 + warp2 * 2.4 + 4.7;
            float ray1 = smoothstep(0.16, 0.90, fbm2(float2(arc1 * 2.6 + at * 0.24, at * 0.08)))
                       * (0.52 + 0.48 * pow(0.5 + 0.5 * sin(arc1 * 14.0 + at * 1.15 + fbm2(float2(arc1, at * 0.1)) * 4.0), 2.0));
            float ray2 = smoothstep(0.18, 0.92, fbm2(float2(arc2 * 2.3 - at * 0.20, at * 0.07 + 2.3)))
                       * (0.50 + 0.50 * pow(0.5 + 0.5 * sin(arc2 * 11.5 - at * 0.95), 2.0));
            float ray3 = smoothstep(0.22, 0.90, fbm2(float2(q.x * 6.5 + at * 0.18, 1.7 + at * 0.05)));

            // Sharp luminous ~100 km lower border, tall exponential upward veil, and higher-reaching vertical rays.
            float baseEnv = smoothstep(0.0, 0.085, u) * exp(-u * 2.55);
            float rayEnv  = smoothstep(0.0, 0.11, u) * exp(-u * 1.55);
            float dens1 = c1 * (baseEnv * 0.55 + rayEnv * ray1 * 1.25);
            float dens2 = c2 * (baseEnv * 0.48 + rayEnv * ray2 * 1.15);
            float dens3 = c3 * (baseEnv * 0.40 + rayEnv * ray3 * 0.90);
            float dens = dens1 + dens2 + dens3;

            // Physically stratified altitude emission spectrum:
            //   95-105 km: subtle rose-magenta N2 rim on intense folds
            //   105-155 km: luminous emerald-green O I (557.7 nm)
            //   155-210 km: cool teal-cyan transition
            //   210-300 km: ethereal violet -> deep crimson-plum O I (630.0 nm)
            float3 coreGreen = lerp(float3(0.14, 0.96, 0.46), skyAurora.rgb * 1.15, 0.35);
            float3 midTeal   = float3(0.10, 0.70, 0.66);
            float3 highViol  = float3(0.48, 0.13, 0.72);
            float3 tipCrim   = float3(0.62, 0.10, 0.34);
            float3 lowPink   = float3(0.88, 0.18, 0.54);

            float3 aCol = lerp(coreGreen, midTeal, smoothstep(0.22, 0.52, u));
            aCol = lerp(aCol, highViol, smoothstep(0.46, 0.78, u));
            aCol = lerp(aCol, tipCrim, smoothstep(0.76, 1.00, u));
            float pinkEdge = (1.0 - smoothstep(0.04, 0.14, u)) * smoothstep(0.32, 0.75, dens1 + dens2);
            aCol = lerp(aCol, lowPink, pinkEdge * 0.55);

            acc += aCol * dens;
        }
        col += acc * skySunCol.w * (0.105 * 24.0 / float(aSteps)) * horizFade;
    }
    // Clouds (thin layered).
    if (skyMoonDir.w > 0 && up > 0.0) {
        float2 q = d.xz / (up + .08) * 1.2 + float2(TIME * .004, 0);
        float c = smoothstep(.45, .85, fbm2(q * 1.4));
        float3 cc = lerp(skyHorizon.rgb * 1.05, skyZenith.rgb * .8, skyAurora.w) + skySunCol.rgb * pow(saturate(cs), 6) * .3;
        col = lerp(col, cc, c * skyMoonDir.w * saturate(up * 8));
    }
    // Milky Way: a dusty band of dense faint stars on a great circle crossing the view.
    if (skyMisc.y > 0 && up > 0) {
        float b = dot(d, normalize(float3(.925, -1, -.25)));
        float band = exp(-b * b * 70);
        float n = fbm3(d * 6), dust = smoothstep(.45, .7, fbm3(d * 14 + 3));
        float3 mw = lerp(float3(.5, .55, .75), float3(.95, .82, .62), saturate(1 - abs(b) * 5)) * band * (.35 + .9 * n) * (1 - .8 * dust * saturate(band * 2));
        float3 sp = d * 900; float3 c = floor(sp); float h = hash13(c);
        float st = step(.975 - band * .06, h) * smoothstep(.3, 0, length(frac(sp) - .5));
        col += (mw * .07 + st * .5 * (.3 + band)) * skyMisc.y * saturate(up * 4);
    }
    // Realistic shooting star (all nighttime scenes): smooth great-circle flight, tapered front & back burnout
    // (zero blunt end-chop!), and on Ultra-High a multi-second trail of twinkling, drifting ablation sparks!
    if (skyMisc.x >= 0 && skyMisc.x < 1 && up > 0.01) {
        float t = skyMisc.x;
        bool highQ = QUALITY > 1.5;
        float3 a = normalize(skyMeteorA.xyz), b = normalize(skyMeteorB.xyz);
        float bright = max(skyMeteorA.w, 0.5), tint = skyMeteorB.w;
        float3 tang = normalize(b - a * dot(a, b));
        float3 sideN = normalize(cross(a, tang));
        float arcTotal = max(acos(clamp(dot(a, b), -1.0, 1.0)), 1e-4);
        float sArc = atan2(dot(d, tang), max(dot(d, a), 1e-4));
        float nArc = dot(d, sideN);

        // On Ultra-High, t spans ~6.0 s: bolide streaks across [0..0.24], leaving lingering sparks for ~4.5 s!
        float flightEnd = highQ ? 0.24 : 0.68;
        float durSec = highQ ? 6.0 : 1.9;
        float headRaw = t / flightEnd;
        float u = saturate(headRaw * (0.86 + 0.14 * min(headRaw, 1.25)));
        float headArc = u * arcTotal;
        float3 hp = normalize(a * cos(headArc) + tang * sin(headArc));
        float distHead = length(d - hp);

        float flareZ = (headRaw - 0.66) / 0.16;
        float headEnv = smoothstep(0.0, 0.12, headRaw) * (1.0 - smoothstep(0.76, 1.04, headRaw))
                      * (0.85 + 0.55 * exp(-flareZ * flareZ));
        float wakeFadeEnd = highQ ? 0.50 : 1.0;
        float wakeEnv = smoothstep(0.0, 0.08, headRaw) * (1.0 - smoothstep(flightEnd * 0.72, wakeFadeEnd, t));

        float behind = headArc - sArc;
        float across = abs(nArc);
        float tailLen = min(headArc + 0.008, 0.34 * (0.42 + 0.58 * smoothstep(0.0, 0.36, headRaw)));
        float post = saturate((headRaw - 0.74) / 0.34);
        // Smooth teardrop nose cap & feathered wake taper so burnout never leaves a square chopped-off end!
        float frontCap = lerp(smoothstep(-0.0022, 0.0055, behind), smoothstep(0.002, 0.048, behind), post);
        float backCap  = smoothstep(tailLen, tailLen * 0.12, behind) * smoothstep(-0.004, 0.014, sArc);
        float inTail   = frontCap * backCap;

        float coreW = lerp(0.0011, 0.0020, post) * (1.0 - 0.38 * saturate(behind / max(tailLen, 0.02)));
        float core = smoothstep(coreW, 0.0, across) * exp(-max(behind, 0.0) / 0.115) * inTail;
        float sheath = smoothstep(lerp(0.0026, 0.0044, post), 0.0, across) * exp(-max(behind, 0.0) / 0.155) * inTail;
        float head = (smoothstep(0.0017, 0.0, distHead) * 2.5 + exp(-distHead * 420.0) * 0.42) * headEnv;

        float3 headCol = float3(0.95, 0.98, 1.0);
        float3 wakeCol = lerp(float3(1.0, 0.84, 0.58), float3(0.68, 1.0, 0.86), tint);
        float3 trailCol = lerp(headCol, wakeCol, saturate(max(behind, 0.0) / 0.095 + post * 0.65));
        float3 mAdd = headCol * head + trailCol * (core * 2.1 + sheath * 0.42) * wakeEnv;

        if (highQ && sArc > -0.012 && sArc < headArc + 0.004 && across < 0.042) {
            float gravS = -tang.y, gravN = -sideN.y;
            float3 sparkAcc = 0;
            [unroll] for (int layer = 0; layer < 2; layer++) {
                float density = layer == 0 ? 190.0 : 320.0;
                float coord = sArc * density + layer * 17.3;
                float baseCell = floor(coord);
                [unroll] for (int nb = -1; nb <= 1; nb++) {
                    float cid = baseCell + nb;
                    float h1 = hash12(float2(cid, tint * 97.1 + layer * 13.7));
                    float h2 = hash12(float2(cid + 31.4, tint * 53.9 + layer * 7.1));
                    float h3 = hash12(float2(cid + 71.9, tint * 19.3 + layer * 29.3));
                    if (h1 >= 0.32) {
                        float sparkS0 = (cid + 0.15 + 0.70 * h2) / density;
                        if (sparkS0 > 0.005 && sparkS0 < arcTotal * 0.985) {
                            float tBirth = (sparkS0 / arcTotal) * flightEnd;
                            float ageSec = (t - tBirth) * durSec;
                            float lifeSec = lerp(2.4, 4.9, h3 * h3) * (layer == 0 ? 1.08 : 0.85);
                            if (ageSec > 0.0 && ageSec < lifeSec) {
                                float lifeU = ageSec / lifeSec;
                                float drift = 0.0024 * ageSec * (1.0 - 0.35 * lifeU);
                                float gravDrop = 0.0013 * ageSec * ageSec * (0.6 + 0.8 * h1);
                                float turb = (h2 - 0.5) * 0.0062 * ageSec + 0.0011 * sin(ageSec * 2.4 + h1 * 12.0);
                                float curS = sparkS0 + gravS * gravDrop - drift * (0.4 + 0.6 * h3);
                                float curN = gravN * gravDrop + turb;
                                float dist = length(float2(sArc - curS, nArc - curN));
                                float sparkR = (layer == 0 ? 0.00135 : 0.00095) * (1.0 - 0.32 * lifeU);
                                float spot = smoothstep(sparkR, 0.0, dist) + exp(-dist * 1150.0) * 0.22;
                                float tw = 0.48 + 0.52 * sin(ageSec * (9.5 + 14.0 * h2) + h1 * 31.4);
                                tw = 0.35 + 0.95 * tw * tw;
                                float env = smoothstep(0.0, 0.05, lifeU) * pow(saturate(1.0 - lifeU), 1.35);
                                float3 cHot = float3(1.0, 0.95, 0.80);
                                float3 cMid = lerp(float3(1.0, 0.66, 0.24), float3(0.75, 0.96, 0.78), tint * 0.35);
                                float3 cCool = float3(0.92, 0.24, 0.08);
                                float3 sCol = lifeU < 0.42 ? lerp(cHot, cMid, lifeU / 0.42) : lerp(cMid, cCool, (lifeU - 0.42) / 0.58);
                                sparkAcc += sCol * (spot * env * tw * (layer == 0 ? 1.95 : 1.20));
                            }
                        }
                    }
                }
            }
            mAdd += sparkAcc;
        }
        col += mAdd * bright * saturate(up * 6.0);
    }
    return col;
}

// Inverse of the composite's tone-map (post.hlsl aces, the Narkowicz fit), so a photograph drawn into the HDR scene
// comes out of the composite as it went in (before the plate's grade).
float3 invAces(float3 y) {
    y = min(y, .985);
    float3 a = 2.43 * y - 2.51, b = .59 * y - .03, c = .14 * y;
    return (-b - sqrt(max(b * b - 4 * a * c, 0))) / (2 * a);
}

// Yellowstone Lower Falls river S-bend centerline x_c(uv.y) fitted directly to yellowstone_c.jpg (2560x1200):
// Bend 1: plunge pool SW -> sharp WSW hook around upper snow spit -> Bend 2: wide left basin -> SE curve around
// lower-left snowbank -> Bend 3: SW exit down the bottom whitewater rapids (Session 15 Item 7.1).
float ysRiverCenterX(float y) {
    // Smooth piecewise-cubic Hermite blend across 7 measured channel-center knots in uv.y in [0.76..1.00]
    static const float ky[7] = { 0.768, 0.800, 0.826, 0.865, 0.896, 0.935, 0.996 };
    static const float kx[7] = { 0.499, 0.490, 0.471, 0.451, 0.446, 0.456, 0.440 };
    if (y <= ky[0]) return kx[0];
    [unroll] for (int k = 0; k < 6; k++) {
        if (y <= ky[k + 1]) {
            float u = saturate((y - ky[k]) / (ky[k + 1] - ky[k]));
            float s = u * u * (3.0 - 2.0 * u);
            return lerp(kx[k], kx[k + 1], s);
        }
    }
    return kx[6];
}

// Curved 3-phase Hann advection following the exact S-bend river tangent (2-step RK2 backtrack along centerline!)
float3 backdropFlowRiver(float2 uv, float lenPx, float rate, float2 texel, float2 dx, float2 dy, float t) {
    float c = t * rate;
    float3 acc = 0;
    float asp = texel.y / max(texel.x, 1e-6); // W / H (~2.133)
    [unroll] for (int k = 0; k < 3; k++) {
        float p = frac(c + k * 0.33333333);
        float w = 0.5 - 0.5 * cos(6.2831853 * p);
        float stepPx = lenPx * (p - 0.5);
        // Step 1: local tangent at uv.y
        float d1 = (ysRiverCenterX(uv.y + 0.004) - ysRiverCenterX(uv.y - 0.004)) / 0.008;
        float2 t1 = normalize(float2(d1 * asp, 1.0)) * texel;
        float2 mid = uv - t1 * (stepPx * 0.5);
        // Step 2: midpoint tangent (RK2) so advected sample curves smoothly around each S-bend!
        float d2 = (ysRiverCenterX(mid.y + 0.004) - ysRiverCenterX(mid.y - 0.004)) / 0.008;
        float2 t2 = normalize(float2(d2 * asp, 1.0)) * texel;
        acc += backdropTex.SampleGrad(linearClamp, uv - t2 * stepPx, dx, dy).rgb * w;
    }
    return acc * 0.66666667;
}

// Smooth 3-phase Hann-windowed photograph advection: 3 phases 120 deg apart with C1 cosine weights (constant sum = 1.5,
// zero derivative at wrap boundaries) completely eliminate the periodic pulsing/jumping of 2-phase triangle blends.
float3 backdropFlow3(float2 uv, float2 dir, float len, float rate, float2 dx, float2 dy, float t) {
    float c = t * rate;
    float3 acc = 0;
    [unroll] for (int k = 0; k < 3; k++) {
        float p = frac(c + k * 0.33333333);
        float w = 0.5 - 0.5 * cos(6.2831853 * p);
        acc += backdropTex.SampleGrad(linearClamp, uv - dir * len * (p - 0.5), dx, dy).rgb * w;
    }
    return acc * 0.66666667;
}

float4 PS_Sky(SkyOut i) : SV_Target {
    float4 p = mul(invViewProj, float4(i.ndc, 0.0001, 1)); p.xyz /= p.w;
    float3 d = normalize(p.xyz - camPos.xyz);
    float3 col = skyColor(d);
    // The photograph, seen through the card's lens by direction, so the planar reflection mirrors it too.
    if (backdropA.w > .5 && d.z < -.02) {
        float2 card = float2(640 + backdropC.x * d.x / -d.z, backdropC.y - backdropC.x * d.y / -d.z);
        float W, H; backdropTex.GetDimensions(W, H);
        float2 uv = (card - backdropA.xy) / (backdropA.z * float2(W, H));
        if (all(uv > 0) && all(uv < 1)) {
            float2 dx = ddx(uv), dy = ddy(uv), texel = 1 / float2(W, H);
            float4 ph = backdropTex.SampleGrad(linearClamp, uv, dx, dy);
            // Smooth continuous water animation (Yellowstone Lower Falls & river): always driven by unstepped FTIME
            // with 3-phase Hann advection + monotonic scrolling T_FALLS / T_WATER detail so flow is unmistakable.
            float2 an = backdropAnim.SampleGrad(linearClamp, uv, dx, dy).rg;
            if (an.x + an.y > .004) {
                float t = FTIME, cardPx = 1 / backdropA.z;
                float2 cuv = card / float2(1280, 600);
                // River: curvilinear S-bend coordinates & RK2 tangent advection so every current, ripple & foam ribbon
                // visibly curves around the snow spit, wide basin bend, lower snowbank hook, and rapids (Session 15 Item 7.1)!
                if (an.x > .004) {
                    float asp = W / max(H, 1.0);
                    float xc = ysRiverCenterX(uv.y);
                    float dxdy = (ysRiverCenterX(uv.y + 0.005) - ysRiverCenterX(uv.y - 0.005)) / 0.010;
                    float2 tang = normalize(float2(dxdy * asp, 1.0));
                    float2 norm = float2(-tang.y, tang.x);
                    // Curvilinear channel coordinates: acrossR perpendicular to bent channel, alongR true arc-length downstream
                    float acrossR = (uv.x - xc) * asp * tang.y;
                    float alongR = (uv.y - 0.768) * (1.0 + 0.32 * abs(dxdy * asp)) + (uv.x - xc) * asp * tang.x * 0.35;
                    float2 ripVec = norm * (0.75 * sin(2.1 * t + 195.0 * alongR + 1.8 * sin(48.0 * acrossR)))
                                  + tang * (0.35 * cos(1.65 * t + 52.0 * acrossR + 155.0 * alongR));
                    float2 ruv = uv + ripVec * cardPx * texel * an.x * 0.90;
                    float3 rFine = backdropFlowRiver(ruv, 15.0, 0.95, texel, dx, dy, t);
                    float3 rBroad = backdropFlowRiver(ruv, 26.0, 0.54, texel, dx, dy, t + 0.19);
                    float3 river = lerp(rFine, rBroad, 0.45);
                    // Monotonic downstream ripples, aerated whitewater foam veins, and crisp cold-water glints following bends
                    float n1 = fbm2(float2(acrossR * 76.0, alongR * 26.0 - t * 2.25));
                    float n2 = fbm2(float2(acrossR * 140.0 + 3.7, alongR * 42.0 - t * 3.20));
                    float foamVein = smoothstep(0.57, 0.80, n1 * 0.62 + n2 * 0.38);
                    float plungeFoam = smoothstep(0.84, 0.77, uv.y) * smoothstep(0.38, 0.72, n1);
                    float rapidsBoost = smoothstep(0.93, 0.99, uv.y) * smoothstep(0.45, 0.75, n2) * 0.28;
                    float glint = pow(saturate(n2 * 1.25 - 0.18), 5.0) * smoothstep(0.45, 0.78, n1);
                    if (TEX_ON) {
                        float2 wuv = float2(acrossR * 30.0, alongR * 22.0 - t * 1.35);
                        float wDetail = matSurf.SampleGrad(wrapAniso, float3(wuv, T_WATER), dx * 30, dy * 22).z;
                        float wDetail2 = matSurf.SampleGrad(wrapAniso, float3(wuv * 1.9 + float2(0.31, -t * 0.70), T_WATER), dx * 52, dy * 38).z;
                        float shimmer = (wDetail * 0.6 + wDetail2 * 0.4 - 0.46) * 0.32;
                        river = saturate(river + shimmer * (0.28 + river));
                    }
                    river = saturate(river + float3(0.08, 0.11, 0.14) * (n1 - 0.48) * 0.55);
                    river = lerp(river, float3(0.76, 0.82, 0.88), saturate(foamVein * 0.32 + plungeFoam * 0.42 + rapidsBoost));
                    river = saturate(river + float3(0.85, 0.90, 0.96) * glint * 0.44);
                    ph.rgb = lerp(ph.rgb, river, an.x);
                }
                // Waterfall: tightly bounded below the narrow brink lip (uv.y >= 0.505) with smooth brink ramp + gravity acceleration.
                if (an.y > .004) {
                    float brinkRamp = smoothstep(0.504, 0.530, uv.y);
                    float dropFrac = saturate((uv.y - 0.504) / 0.265);
                    float gravBoost = (0.55 + 0.45 * brinkRamp) * (0.78 + 0.78 * sqrt(dropFrac + 0.06));
                    float2 fDir = float2(0, 1) * texel;
                    float3 fFine = backdropFlow3(uv, fDir, 20.0 * gravBoost, 1.55, dx, dy, t);
                    float3 fCoarse = backdropFlow3(uv, fDir, 34.0 * gravBoost, 0.88, dx, dy, t + 0.23);
                    float3 falls = lerp(fFine, fCoarse, 0.46);
                    // High-contrast vertical surging water filaments & billowing aerated plumes (monotonic downward, zero loop jump)
                    float chuteA = fbm2(float2(uv.x * 180.0, uv.y * 18.0 - t * 3.4 * gravBoost));
                    float chuteB = fbm2(float2(uv.x * 310.0 + 4.3, uv.y * 28.0 - t * 4.8 * gravBoost));
                    float surge = (chuteA * 0.60 + chuteB * 0.40 - 0.46);
                    if (TEX_ON) {
                        float2 s1 = float2(uv.x * 64.0, uv.y * 15.0 - t * (1.85 * gravBoost));
                        float2 s2 = float2(uv.x * 112.0 + 0.37, uv.y * 24.0 - t * (2.65 * gravBoost));
                        float st1 = matSurf.SampleGrad(wrapAniso, float3(s1, T_FALLS), dx * 64, dy * 15).z;
                        float st2 = matSurf.SampleGrad(wrapAniso, float3(s2, T_FALLS), dx * 112, dy * 24).z;
                        surge = surge * 0.55 + (st1 * 0.58 + st2 * 0.42 - 0.47) * 0.65;
                    }
                    float lum = dot(falls, float3(0.299, 0.587, 0.114));
                    falls = saturate(falls + surge * 0.40 * smoothstep(0.14, 0.68, lum) * (0.45 + 0.55 * brinkRamp));
                    // Dynamic plunge-pool spray & billowing aerated white mist near the bottom of the drop
                    float plunge = smoothstep(0.68, 0.77, uv.y);
                    float mist = fbm2(float2(uv.x * 46.0 + t * 0.18, uv.y * 28.0 + t * 0.55));
                    falls = lerp(falls, float3(0.90, 0.93, 0.96), plunge * smoothstep(0.35, 0.78, mist) * 0.36);
                    ph.rgb = lerp(ph.rgb, falls, an.y * (0.30 + 0.70 * brinkRamp));
                }
            }
            float3 photo = invAces(ph.rgb);
            photo = lerp(dot(photo, float3(.2126, .7152, .0722)).xxx, photo, backdropC.z) * backdropB.rgb;
            // The set's sun over the photograph (it lights the 3D set, so it should show where it is).
            float cs = dot(d, normalize(skySunDir.xyz));
            photo += backdropB.w * skySunCol.rgb * (pow(saturate(cs), 30) * .2 + pow(saturate(cs), 300) * .8 + pow(saturate(cs), 3000) * 3 +
                                                    smoothstep(.99994, .99997, cs) * 30);
            col = lerp(col, photo, ph.a);
        }
    }
    return float4(col, 5000);
}

// ------------------------------------------------------------------ snowfall
// fx: kind (0 soft distant flake, 1 crystal near the lens), spin (rad), tumble squash (0..1), per-flake seed.
struct FlakeOut { float4 pos : SV_Position; float2 uv : UV; float3 col : COLOR; float a : ALPHA; float depth : DEPTH; float4 fx : FLAKE; };
FlakeOut VS_Snow(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    FlakeOut o;
    float h1 = hash12(float2(iid, 1.7)), h2 = hash12(float2(iid, 9.1)), h3 = hash12(float2(iid, 4.3)), h4 = hash12(float2(iid, 7.7));
    float t = TIME;
    float2 corner = float2((vid & 1) ? 1 : -1, (vid & 2) ? 1 : -1);
    o.col = skyAmb.rgb * 1.6 + sunColor.rgb * .25;
    // A few big six-armed crystals drift down close to the lens whenever it snows (more of them in heavier snow).
    uint crystals = QUALITY < 0.5 ? 0u : (uint)ceil(saturate(groundAmb.w) * (QUALITY > 1.5 ? 14.0 : 9.0));
    if (iid < crystals) {
        float d = lerp(0.75, 2.4, h3);
        float top = lensP.y / lensP.x * d + 0.08, bottom = -(600 - lensP.y) / lensP.x * d - 0.08;
        float speed = 0.28 + h4 * 0.2;
        float y = lerp(top, bottom, frac(h2 + t * speed / (top - bottom)));
        float spreadC = d * 640 / lensP.x;
        float flutter = sin(t * (1.1 + h1) + h1 * 20) * 0.10 + sin(t * (2.3 + h2) + h4 * 13) * 0.035 + rimColor.w * t * 0.06;
        float x = (frac(h1 + flutter / (2 * spreadC)) * 2 - 1) * spreadC;
        float3 wpC = camPos.xyz + float3(x, y, -d);
        float sizeC = (0.016 + 0.010 * h1) * (STYLE > .5 ? 1.25 : 1.0);
        float4 cc = mul(viewProj, float4(wpC, 1));
        cc.xy += corner * sizeC * lensP.x / float2(640, 300) * (cc.w / d);
        o.pos = cc; o.uv = corner;
        o.col = min(o.col * 1.8 + 0.06, 1.6);   // close to the lens, a crystal catches more of the light
        o.a = saturate(groundAmb.w * 3.0) * 0.92;
        o.depth = d;
        float spinDir = h3 > .5 ? 1 : -1;
        o.fx = float4(1, h1 * 6.2832 + t * (0.35 + 0.5 * h2) * spinDir, 0.55 + 0.45 * abs(cos(t * (0.6 + 0.5 * h4) + h1 * 9)), frac(h1 * 7.31 + h4));
        return o;
    }
    float zNear = 1.2, zFar = 55;
    float z = -lerp(zNear, zFar, h3 * h3);
    float spread = -z * 640 / lensP.x * 1.15;
    float H = 16;
    float speed = 0.55 + h4 * .5;
    float y = H - frac(h2 + t * speed / H) * H;
    float sway = sin(t * (0.6 + h1) + h1 * 30) * 0.35 + rimColor.w * t * 0.25;
    float x = (frac(h1 + sway / (2 * spread)) * 2 - 1) * spread;
    float3 wp = camPos.xyz + float3(x, y - camPos.y, z);
    float size = (0.006 + h4 * .012) * (STYLE > .5 ? 1.6 : 1.0);
    // Keep distant flakes around a pixel wide.
    size = max(size, -z / lensP.x * 1.1);
    float4 c = mul(viewProj, float4(wp, 1));
    c.xy += corner * size * lensP.x / float2(640, 300) * (c.w / max(-z, .1)) ;
    o.pos = c; o.uv = corner;
    o.a = saturate(groundAmb.w * 1.2) * smoothstep(zFar, zFar * .6, -z) * smoothstep(zNear, zNear + 2, -z);
    o.depth = -z;
    o.fx = 0;
    return o;
}
// A stellar dendrite: six arms (hexagonal symmetry) with three pairs of 60-degree side branches and a hexagonal plate
// at the centre, anti-aliased by the pixel footprint. seed varies the branch stations, lengths and arm width.
float snowCrystal(float2 uv, float seed) {
    float r = length(uv);
    float px = max(fwidth(uv.x), fwidth(uv.y)) * 0.9 + 0.004;
    float sector = 1.0471976;                                   // 60 degrees
    float a6 = abs(frac(atan2(uv.y, uv.x) / sector + 0.5) - 0.5) * sector;
    float2 p = float2(cos(a6), sin(a6)) * r;                    // x along the nearest arm, y across it
    float w = 0.045 + 0.02 * seed;
    float arm = (1 - smoothstep(w - px, w + px, p.y)) * (1 - smoothstep(0.93 - px, 0.93 + px, p.x));
    float shape = arm;
    [unroll] for (int k = 0; k < 3; k++) {
        float s = 0.30 + 0.21 * k + 0.06 * (seed - 0.5), L = (0.30 - 0.075 * k) * (0.8 + 0.4 * frac(seed * 3.7 + k * 0.31));
        float2 q = p - float2(s, 0), dir = float2(0.5, 0.8660254);
        float d = length(q - dir * clamp(dot(q, dir), 0, L));
        shape = max(shape, 1 - smoothstep(w * 0.8 - px, w * 0.8 + px, d));
    }
    float hexR = 0.15 + 0.05 * seed, hexD = dot(p, float2(0.8660254, 0.5));
    float plate = 1 - smoothstep(hexR - px, hexR + px, hexD);
    float rim = plate * smoothstep(hexR - 0.06 - px, hexR - 0.06 + px, hexD);
    shape = max(shape, plate * 0.55 + rim * 0.45);
    return saturate(shape) * (1 - smoothstep(0.97, 1.0, r));
}
float4 PS_Snow(FlakeOut i) : SV_Target {
    if (i.fx.x > .5) {
        float s = sin(i.fx.y), c = cos(i.fx.y);
        float2 uv = float2(c * i.uv.x - s * i.uv.y, s * i.uv.x + c * i.uv.y);
        uv.y /= max(i.fx.z, 0.2);                               // tumbling: the crystal foreshortens
        float shape = snowCrystal(uv, i.fx.w);
        float glow = 0.25 * (1 - smoothstep(0.0, 0.9, length(i.uv)));   // soft halo so it reads against dark sets
        float a = saturate(shape + glow * shape + glow * 0.15) * i.a;
        return float4(i.col * a, a);
    }
    float r = length(i.uv); float a = smoothstep(1, .25, r) * i.a;
    return float4(i.col * a, a);
}

// ------------------------------------------------------------------ CPU particles
struct PartIn { float4 posSize : PPOS; float4 col : PCOL; float4 kind : PKIND; };
struct PartOut { float4 pos : SV_Position; float2 uv : UV; float4 col : COLOR; float kind : KIND; float3 wp : WPOS; };
PartOut VS_Part(uint vid : SV_VertexID, PartIn p) {
    PartOut o; float2 corner = float2((vid & 1) ? 1 : -1, (vid & 2) ? 1 : -1);
    float4 c = mul(viewProj, float4(p.posSize.xyz, 1));
    c.xy += corner * p.posSize.w * lensP.x / float2(640, 300);
    o.pos = c; o.uv = corner; o.col = p.col; o.kind = p.kind.x; o.wp = p.posSize.xyz; return o;
}
float4 PS_Part(PartOut i) : SV_Target {
    float r = length(i.uv);
    if (i.kind < .5) { float a = smoothstep(1, .2, r) * i.col.a; return float4(i.col.rgb * a, a); }           // soft (premultiplied)
    if (i.kind < 1.5) { float a = pow(saturate(1 - r), 2.2) * i.col.a; return float4(i.col.rgb * a, 0); }     // glow (additive)
    if (i.kind < 2.5) { float a = smoothstep(1, 0, r) * i.col.a; return float4(i.col.rgb * a * (1.5 + vnoise(float3(i.uv * 3, TIME * 6))), 0); }
    if (i.kind > 3.5) {   // waterfall spray / plunge-pool mist: soft billowing haze that masks the falls-to-river seam
        float n = vnoise(float3(i.uv * 1.6 + i.wp.xz * .04, FTIME * .24 + i.wp.y * .03)) * .55
                + vnoise(float3(i.uv * 3.6 + i.wp.zx * .06, FTIME * .38)) * .30
                + vnoise(float3(i.uv * 7.5 + i.wp.xy * .09, FTIME * .55)) * .15;
        float softEdge = smoothstep(1.0, 0.12, r + (n - 0.5) * 0.65);
        float a = softEdge * softEdge * (0.55 + 0.60 * n) * i.col.a;
        return float4(i.col.rgb * (0.86 + 0.22 * saturate(i.uv.y * .5 + .5) + 0.12 * n) * a, a);
    }
    float a = smoothstep(1, 0, r) * i.col.a * (0.6 + 0.4 * vnoise(float3(i.uv * 2 + i.wp.xy, TIME * .5)));
    return float4(i.col.rgb * a, a);
}
