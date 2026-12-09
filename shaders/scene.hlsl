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
    float4 lightPos[48];   // kMaxLights (src/render/frame.hpp)
    float4 lightCol[48];
    float4 counts;      // numLights, numSnow, shadowsOn, _
    float4 skyZenith;   // rgb, sunSize
    float4 skyHorizon;  // rgb, sunGlow
    float4 skyHaze;     // rgb, moon
    float4 skySunDir;   // xyz, stars
    float4 skySunCol;   // rgb, aurora
    float4 skyMoonDir;  // xyz, clouds
    float4 skyAurora;   // rgb, cloudShade
    float4 skyMisc;     // meteor, _, _, _
};

StructuredBuffer<float4> bones : register(t0);
Texture2DArray<float> shadowMap : register(t1);
Texture2D<float4> reflectionTex : register(t2);
SamplerComparisonState shadowCmp : register(s0);
SamplerState linearClamp : register(s1);

static const float PI = 3.14159265;
#define STYLE (sunDir.w)
#define TIME (camPos.w)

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
float3 srgbToLinear(float3 c) { return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }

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
    float4 col : COLOR;       // linear albedo, alpha
    nointerpolation float4 mat : MAT; // material, emissive, variation, _
    float clip : SV_ClipDistance0;
};

float3x4 boneAt(uint i) { return float3x4(bones[i * 3], bones[i * 3 + 1], bones[i * 3 + 2]); }

void transformVertex(VSIn v, out float3 wp, out float3 wn) {
    float3 p = v.pos, n = v.nrm;
    if (v.mat.y >= 0) {
        uint o = (uint)v.mat.y; float3 sp = 0, sn = 0;
        [unroll] for (int k = 0; k < 4; k++) {
            float w = v.bw[k]; if (w <= 0) continue;
            float3x4 m = boneAt(o + v.bi[k]);
            sp += w * mul(m, float4(p, 1)); sn += w * mul((float3x3)m, n);
        }
        p = sp; n = sn;
    }
    float3x4 w = float3x4(v.r0, v.r1, v.r2);
    wp = mul(w, float4(p, 1));
    float3 c0 = float3(w._11, w._21, w._31), c1 = float3(w._12, w._22, w._32), c2 = float3(w._13, w._23, w._33);
    wn = normalize(cross(c1, c2) * n.x + cross(c2, c0) * n.y + cross(c0, c1) * n.z);
}

PSIn VS_Mesh(VSIn v) {
    PSIn o; float3 wp, wn; transformVertex(v, wp, wn);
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
    o.clip = fogParams.w > .5 ? wp.y - fogParams.z + 0.01 : 1;
    return o;
}

float4 VS_Shadow(VSIn v, uint inst : SV_InstanceID) : SV_Position {
    float3 wp, wn; transformVertex(v, wp, wn);
    return mul(viewProj, float4(wp, 1)); // viewProj holds the light matrix during the shadow pass
}

// ------------------------------------------------------------------ lighting
#define REFLECT_PASS (fogParams.w > .5)
float shadowAt(float3 wp, float3 n) {
    if (counts.z < .5) return 1;
    [loop] for (int c = 0; c < 2; c++) {
        // Normal offset (geometric normal) of ~2 texels of this cascade removes acne on bumpy snow.
        float3 p = wp + n * (c == 0 ? 0.05 : 0.2);
        float4 s = mul(shadowVP[c], float4(p, 1));
        float2 uv = float2(s.x * .5 + .5, .5 - s.y * .5);
        if (all(uv > 0.01) && all(uv < 0.99) && s.z < 1) {
            float bias = c == 0 ? 0.0008 : 0.0016;
            if (REFLECT_PASS) return shadowMap.SampleCmpLevelZero(shadowCmp, float3(uv, c), s.z - bias);
            float soft = STYLE > .5 ? 1.0 : 1.8;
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

struct Surf { float3 albedo; float3 n; float rough; float spec; float wrap; float sheen; float sss; float3 sssColor; float3 emit; float rim; float glint; float ao; };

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
    float specTerm = D_GGX(nh, a) * F * 0.25 / max(nv * saturate(nl) + 0.15, 0.15) * saturate(nl);
    float3 sun = sunColor.rgb * (1 - sunColor.w * 0.08 * sin(TIME * 23.0));
    col += s.albedo * sun * diff * sh / PI * PI * 0.32;
    col += sun * specTerm * sh * 0.32;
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
    // Point lights.
    int nlights = (int)counts.x;
    for (int i = 0; i < nlights; i++) {
        float3 d = lightPos[i].xyz - wp; float dist = length(d); float r = lightPos[i].w;
        if (dist > r) continue;
        float3 l = d / dist;
        float att = saturate(1 - dist / r); att *= att; att /= (1 + dist * dist * 0.4);
        float fl = 1 - lightCol[i].w * (0.18 * sin(TIME * 17.0 + i * 3.1) + 0.12 * sin(TIME * 31.0 + i * 1.7));
        float pl = saturate((dot(N, l) + s.wrap) / (1 + s.wrap));
        float3 hh = normalize(l + V);
        col += lightCol[i].rgb * fl * att * (s.albedo * pl + D_GGX(saturate(dot(N, hh)), a) * F * 0.08 * saturate(dot(N, l)));
    }
    // Glints (snow crystals, glitter).
    if (s.glint > 0 && !REFLECT_PASS) {
        float3 cell = floor(wp * (STYLE > .5 ? 260 : 180));
        float h = hash13(cell);
        float3 gn = normalize(float3(hash13(cell + 1.7), hash13(cell + 5.1), hash13(cell + 9.3)) * 2 - 1 + N * 1.2);
        float g = pow(saturate(dot(reflect(-V, gn), L)), 900) * step(0.82, h);
        float3 gc = STYLE > .5 ? lerp(float3(1, .85, .6), float3(.7, .85, 1), hash13(cell + 3.3)) : float3(1, 1, 1);
        col += gc * g * s.glint * sun * 3.5 * sh;
        // Point-light glints too (warm sparkles around lamps).
        if (nlights > 0) {
            float3 d = lightPos[0].xyz - wp; float dl = length(d);
            if (dl < lightPos[0].w) col += lightCol[0].rgb * pow(saturate(dot(reflect(-V, gn), d / dl)), 600) * step(0.86, h) * s.glint * 2;
        }
    }
    return col + s.emit;
}

// ------------------------------------------------------------------ materials
float3 bumpNormal(float3 n, float3 p, float freq, float amp) {
    if (REFLECT_PASS) return n;  // reflections are blurred; skip micro detail
    float3 g = vnoiseD(p * freq).xyz;
    g -= n * dot(g, n);
    return normalize(n - g * amp);
}

float3 triPattern(float3 p, float3 n) { return abs(n); }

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
    s.albedo = i.col.rgb; s.n = N; s.rough = .7; s.spec = .03; s.wrap = .15; s.sheen = 0; s.sss = 0; s.sssColor = 0;
    s.emit = 0; s.rim = .35; s.glint = 0; s.ao = 1;
    if (m == 1 || m == 30) { // cloth / felt
        s.rough = .85; s.sheen = mini ? .9 : .5; s.wrap = .3;
        if (mini) { s.n = bumpNormal(N, op + var, 160, .35); s.albedo *= .9 + .2 * vnoise(op * 400); }
        else s.n = bumpNormal(N, op + var, 60, .08);
    } else if (m == 2) { // knit
        s.rough = .9; s.sheen = .8; s.wrap = .35;
        float rows = frac(op.y * 70 + 0.25 * sin(op.x * 220 + op.z * 220));
        s.albedo *= .8 + .25 * smoothstep(.2, .5, rows) * smoothstep(.95, .6, rows);
        s.n = bumpNormal(N, op, mini ? 240 : 140, mini ? .3 : .15);
    } else if (m == 3) { // skin
        s.rough = mini ? .55 : .45; s.spec = .028; s.wrap = .5; s.sss = 1; s.sssColor = float3(1, .35, .25) * s.albedo; s.rim = .5;
        if (mini) { // fingerprinted modelling clay
            float fp = sin(dot(op, float3(310, 170, 260)) + 4 * vnoise(op * 60));
            s.n = bumpNormal(N, op * 1.0 + var, 90, .25); s.n = normalize(s.n + N * 0 + (fp * .04) * normalize(cross(N, float3(.3, 1, .2))));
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
        s.n = bumpNormal(N, wp, mini ? 9 : 3.5, mini ? .55 : .35);
        s.glint = mini ? 1.4 : 1.0;
        if (mini) s.albedo *= .96 + .06 * vnoise(wp * 40); // cotton wadding
    } else if (m == 6) { // ice
        s.rough = .08; s.spec = .03; s.wrap = 0; s.rim = .1;
        float scratch = vnoise(float3(wp.x * 3, 0, wp.z * 40)) * vnoise(float3(wp.x * 40, 0, wp.z * 3));
        s.rough += scratch * .25;
        float dust = smoothstep(.55, .8, fbm3(wp * float3(.6, .6, .6)));
        s.albedo = lerp(i.col.rgb, float3(.85, .9, .95), dust * .6);
    } else if (m == 7) { // water
        s.rough = .05; s.spec = .02; s.wrap = 0; s.rim = 0;
        float t = TIME;
        float3 g = vnoiseD(float3(wp.x * 1.5 + t * .3, t * .4, wp.z * 1.5 - t * .9)).xyz + .5 * vnoiseD(float3(wp.x * 4 - t, t, wp.z * 5 + t * 2)).xyz;
        s.n = normalize(N + float3(g.x, 0, g.z) * .06);
    } else if (m == 8 || m == 9) { // wood / bark
        float3 ap = abs(N);
        float g = m == 8 ? sin(dot(wp, float3(3, 30, 3)) * (ap.y > .7 ? 0 : 1) + 6 * vnoise(wp * float3(2, 18, 2)))
                         : vnoise(wp * float3(8, 1.5, 8)) * 2 - 1;
        s.albedo *= .78 + .22 * (g * .5 + .5);
        s.rough = .8; s.n = bumpNormal(N, wp * float3(1, .2, 1), m == 9 ? 30 : 12, m == 9 ? .6 : .15);
    } else if (m == 10) { // needles
        s.albedo *= .75 + .5 * vnoise(wp * 9);
        s.rough = .7; s.wrap = .5; s.sss = .5; s.sssColor = float3(.3, .6, .2) * s.albedo * 3; s.sheen = .3;
        s.n = bumpNormal(N, wp, 14, .7); s.rim = .1;
    } else if (m == 11 || m == 23) { // stone / rock
        s.albedo *= .7 + .45 * fbm3(wp * (m == 23 ? 1.2 : 4));
        s.rough = .85; s.n = bumpNormal(N, wp, m == 23 ? 2.5 : 8, m == 23 ? .6 : .3); s.rim = .1;
    } else if (m == 12) { // brick (the mortar pattern fades to its average where it would alias)
        float fade = saturate((length(wp - camPos.xyz) - 12) / 22);
        s.albedo *= lerp(brickPattern(wp, N), .9, fade) * (.85 + .3 * vnoise(wp * 13));
        s.rough = .85; s.rim = .1;
    } else if (m == 13 || m == 27) { s.rough = m == 27 ? .25 : .45; s.spec = .6; s.wrap = 0; s.rim = .2; }
    else if (m == 26) { s.rough = .3; s.spec = .9; s.wrap = 0; s.rim = .3; }
    else if (m == 14 || m == 28) { s.rough = m == 28 ? .08 : .25; s.spec = m == 28 ? .5 : .06; s.wrap = .1; s.rim = .4; s.glint = mini && m == 28 ? .5 : 0; }
    else if (m == 15) { s.rough = .05; s.spec = .08; s.wrap = 0; s.rim = 0; }
    else if (m == 16) { s.emit = s.albedo * (4 + i.mat.y); s.albedo *= .2; s.rim = 0; }
    else if (m == 17) { // fire
        float f = vnoise(float3(op.x * 6, op.y * 6 - TIME * 4, op.z * 6 + TIME));
        s.emit = s.albedo * (3 + 3 * f) * (1 + i.mat.y); s.albedo = 0;
    } else if (m == 18) { s.rough = .5; s.spec = .05; s.sheen = .6; s.n = bumpNormal(N, op * float3(1, .2, 1), 200, .25); }
    else if (m == 19) { s.rough = .55; s.spec = .05; s.rim = .2; }
    else if (m == 20) { s.rough = .5; s.spec = .05; if (mini) s.n = bumpNormal(N, wp, 60, .15); }
    else if (m == 21) { s.rough = .95; s.sheen = 1.0; s.wrap = .5; s.sss = .5; s.sssColor = float3(1, 1, 1) * .5; s.n = bumpNormal(N, op, 90, .4); }
    else if (m == 22) { // lit window
        float2 uv = abs(N.x) > abs(N.z) ? wp.zy : wp.xy;
        float glow = .75 + .25 * vnoise(float3(uv * 3, var * 7));
        s.emit = s.albedo * 2.6 * glow * (1 + i.mat.y); s.albedo *= .1; s.rough = .1; s.spec = .3;
    } else if (m == 24) { s.rough = .85; s.sheen = .9; s.wrap = .4; s.n = bumpNormal(N, op, 60, .3); s.rim = .7; }
    else if (m == 25) { s.rough = .6; s.albedo *= .85 + .3 * vnoise(op * 30); }
    else if (m == 29) { // roof (snow capped shingles handled by geometry colour)
        s.rough = .8; s.n = bumpNormal(N, wp, 5, .3);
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
        // Snow lies in thin streaks down the gullies and along the ledges.
        float lie = vnoise(float3(wp.x * 1.4, wp.y * .35, wp.z * 1.4)) * .55 + vnoise(wp * 3.7) * .45 * fine + .22 * (1 - fine);
        float up = nb.y * .65 + s.n.y * .35 + .42 * (lie - .5);
        float snowy = smoothstep(.6, .7, up);
        s.albedo = lerp(s.albedo, float3(.86, .89, .95), snowy);
        s.rough = .9; s.spec = .02; s.wrap = .12; s.rim = .1; s.glint = snowy * .3;
    } else if (m == 35) { // falling water
        float f = vnoise(float3(wp.x * .9, wp.y * .05 + TIME * 1.6, wp.z * .9)) * .6 + vnoise(float3(wp.x * 3.1, wp.y * .17 + TIME * 3.2, wp.z * 3.1)) * .4;
        s.albedo = lerp(float3(.42, .6, .55), float3(.96, .98, 1), smoothstep(.28, .62, f)) * i.col.rgb;
        s.emit = s.albedo * .12; s.rough = .5; s.spec = .03; s.wrap = .6; s.rim = .2; s.sss = .4; s.sssColor = float3(.6, .9, .85);
    } else if (m == 36) { // distant conifer canopy speckled with snow
        float dist = length(wp - camPos.xyz), fine = saturate(1.5 - dist / 2500);
        float sp = vnoise(wp * .09) * .55 + vnoise(wp * .37) * .45 * fine + .45 * (1 - fine) * .5;
        float snowy = smoothstep(.62, .78, sp + (N.y - .9) * .8) * lerp(.3, .8, fine);
        float3 canopy = i.col.rgb * (.65 + .55 * vnoise(wp * .21));
        s.albedo = lerp(canopy, float3(.82, .86, .93), snowy * .75);
        s.rough = .85; s.wrap = .35; s.rim = .05;
        s.n = bumpNormal(N, wp, .25, .45);
    }
    if (i.mat.y > 0 && m != 16 && m != 17 && m != 22) s.emit += s.albedo * i.mat.y;
    // Miniature: everything is a hand-made object - a touch more texture.
    if (mini && m != 6 && m != 7 && m != 15 && m != 16 && m != 17) s.albedo *= .97 + .06 * vnoise(op * 25 + var);
    return s;
}

bool keepsFarRelief(float m) { return m == 34 || m == 36; }  // canyon rock, distant forest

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
    float graze = saturate(ngv * 4 + .15) * saturate(1.4 - length(i.wpos - camPos.xyz) / 60);
    if (keepsFarRelief(i.mat.x)) graze = saturate(ngv * 4 + .15);  // landscape-scale relief keeps its detail at distance
    s.n = normalize(lerp(Ng, s.n, graze) + Ng * 1e-4);
    float nvb = dot(s.n, V);
    if (ngv > 0 && nvb < .08) s.n = normalize(s.n + V * (.08 - nvb));
    float sh = shadowAt(i.wpos, Ng);
    float m = i.mat.x;
    float3 col;
    if (m == 6 || m == 7) {
        // Ice / water: reflection + body colour.
        float3 N = s.n; float nv = saturate(dot(N, V));
        float fres = 0.02 + 0.98 * pow(1 - nv, 5);
        if (m == 6) fres = max(fres, 0.22);
        float3 refl;
        if (lensP.w > .5 && fogParams.w < .5) {
            float2 uv = i.pos.xy * screen.zw + N.xz * (m == 7 ? .02 : .006);
            refl = reflectionTex.SampleLevel(linearClamp, uv, m == 6 ? 0.8 : 0).rgb;
        } else {
            float3 r = reflect(-V, N); refl = lerp(skyHorizon.rgb, skyZenith.rgb, saturate(r.y * 2)) * 1.2;
        }
        float3 body = lightSurface(s, i.wpos, V, sh);
        col = lerp(body, refl, fres * (m == 7 ? .95 : .65));
        float3 L = normalize(sunDir.xyz), H = normalize(L + V);
        col += sunColor.rgb * pow(saturate(dot(N, H)), 400) * 2 * sh;
    } else col = lightSurface(s, i.wpos, V, sh);
    col = fogApply(col, i.wpos);
    float depth = length(i.wpos - camPos.xyz);
    return float4(col, depth);
}

float4 PS_Mesh(PSIn i, bool front : SV_IsFrontFace) : SV_Target {
    if (i.col.a < .999) {
        // Ordered dither for fades of whole objects (no sorting needed).
        float d = hash12(floor(i.pos.xy));
        clip(i.col.a - d);
    }
    return shadeSurface(i, front);
}

// Depth pre-pass for dithered (fading) instances: same coverage as PS_Mesh.
void PS_DepthClip(PSIn i) {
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
    // Aurora curtains.
    if (skySunCol.w > 0 && up > 0.02) {
        float3 acc = 0;
        [loop] for (int k = 0; k < 18; k++) {
            float h = 0.08 + k * 0.022;
            float2 q = d.xz / max(up, 0.05) * h;
            float band = vnoise(float3(q.x * 1.3 + TIME * .02, q.y * 2.5, TIME * .05)) ;
            float curtain = pow(saturate(1 - abs(band - .5) * 5), 3);
            float fall = exp(-k * .17);
            acc += lerp(skyAurora.rgb, float3(.8, .2, .9), k / 24.0) * curtain * fall;
        }
        col += acc * skySunCol.w * .12 * saturate(up * 6);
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
    // Meteor.
    if (skyMisc.x >= 0 && skyMisc.x < 1) {
        float t = skyMisc.x; float3 a = normalize(float3(-.3, .55, -1)), b = normalize(float3(.25, .38, -1));
        float3 hp = normalize(lerp(a, b, t));
        float3 tailDir = normalize(a - b);
        float along = dot(d - hp, tailDir), across = length((d - hp) - tailDir * along);
        col += float3(1, .95, .85) * smoothstep(.0012, 0, across) * saturate(1 - along / .08) * step(0, along) * sin(t * PI) * 3;
    }
    return col;
}

float4 PS_Sky(SkyOut i) : SV_Target {
    float4 p = mul(invViewProj, float4(i.ndc, 0.0001, 1)); p.xyz /= p.w;
    float3 d = normalize(p.xyz - camPos.xyz);
    return float4(skyColor(d), 5000);
}

// ------------------------------------------------------------------ snowfall
struct FlakeOut { float4 pos : SV_Position; float2 uv : UV; float3 col : COLOR; float a : ALPHA; float depth : DEPTH; };
FlakeOut VS_Snow(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    FlakeOut o;
    float h1 = hash12(float2(iid, 1.7)), h2 = hash12(float2(iid, 9.1)), h3 = hash12(float2(iid, 4.3)), h4 = hash12(float2(iid, 7.7));
    float t = TIME;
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
    float2 corner = float2((vid & 1) ? 1 : -1, (vid & 2) ? 1 : -1);
    float4 c = mul(viewProj, float4(wp, 1));
    c.xy += corner * size * lensP.x / float2(640, 300) * (c.w / max(-z, .1)) ;
    o.pos = c; o.uv = corner;
    o.col = skyAmb.rgb * 1.6 + sunColor.rgb * .25;
    o.a = saturate(groundAmb.w * 1.2) * smoothstep(zFar, zFar * .6, -z) * smoothstep(zNear, zNear + 2, -z);
    o.depth = -z;
    return o;
}
float4 PS_Snow(FlakeOut i) : SV_Target {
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
    float a = smoothstep(1, 0, r) * i.col.a * (0.6 + 0.4 * vnoise(float3(i.uv * 2 + i.wp.xy, TIME * .5)));
    return float4(i.col.rgb * a, a);
}
