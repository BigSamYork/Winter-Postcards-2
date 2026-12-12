// Winter Postcards 2 - post-processing: bloom, depth of field, tonemap/grade, crossfade.

cbuffer Post : register(b0) {
    float4 texel;      // 1/w, 1/h of the SOURCE texture, w, h
    float4 grade0;     // exposure, bloom, vignette, grain
    float4 grade1;     // saturation, contrast, style, time
    float4 lift;       // rgb, focusDist
    float4 gain;       // rgb, focusRange
    float4 dof;        // dofAmount(px), tiltShift, weave, fade t
    float4 frame;      // stepIndex / raw t, transitionId, transitionSeed, aspect
    float4 transitionExtra; // MatchCut: (uv0.xy, uv1.xy); ActorWipe: (edgeX, dir, soft, sparkle)
};
Texture2D<float4> src0 : register(t0);
Texture2D<float4> src1 : register(t1);
Texture2D<float4> src2 : register(t2);
SamplerState linearClamp : register(s1);

struct VO { float4 pos : SV_Position; float2 uv : UV; };
VO VS_Full(uint id : SV_VertexID) {
    VO o; float2 p = float2((id << 1) & 2, id & 2); o.uv = p; o.pos = float4(p * float2(2, -2) + float2(-1, 1), 0, 1); return o;
}

float hash12(float2 p) { float3 p3 = frac(float3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return frac((p3.x + p3.y) * p3.z); }

// ---------------------------------------------------------------- bloom
float4 PS_Prefilter(VO i) : SV_Target {
    float2 t = texel.xy;
    float3 c = 0;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, -1), 0).rgb;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, -1), 0).rgb;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, 1), 0).rgb;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, 1), 0).rgb;
    c *= .25;
    // Soft knee: bright things bloom most, but everything contributes a little haze.
    float l = max(c.r, max(c.g, c.b));
    float k = saturate((l - .7) / 1.5);
    return float4(min(c * (0.08 + k), 60), 1);
}
float4 PS_Down(VO i) : SV_Target {
    float2 t = texel.xy; float3 c = src0.SampleLevel(linearClamp, i.uv, 0).rgb * .5;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, -1), 0).rgb * .125;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, -1), 0).rgb * .125;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, 1), 0).rgb * .125;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, 1), 0).rgb * .125;
    return float4(c, 1);
}
float4 PS_Up(VO i) : SV_Target {
    float2 t = texel.xy; float3 c = 0;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, -1), 0).rgb;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(0, -1), 0).rgb * 2;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, -1), 0).rgb;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, 0), 0).rgb * 2;
    c += src0.SampleLevel(linearClamp, i.uv, 0).rgb * 4;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, 0), 0).rgb * 2;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(-1, 1), 0).rgb;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(0, 1), 0).rgb * 2;
    c += src0.SampleLevel(linearClamp, i.uv + t * float2(1, 1), 0).rgb;
    return float4(c / 16, 1);
}

// ---------------------------------------------------------------- depth of field
float cocAt(float2 uv, float depth) {
    float amount = dof.x;
    float byDepth = saturate(abs(depth - lift.w) / max(gain.w, .01) - .15);
    // Tilt-shift: focus band across the subject row, blur grows toward top and bottom.
    float band = saturate(abs(uv.y - .62) / .38);
    float tilt = band * band;
    float c = lerp(byDepth, max(byDepth * .6, tilt), dof.y);
    return c * amount;
}
float4 PS_Dof(VO i) : SV_Target {
    // Runs at half resolution, sampling the full-res HDR (alpha = view distance).
    float4 center = src0.SampleLevel(linearClamp, i.uv, 0);
    float coc = cocAt(i.uv, center.a);
    float2 px = texel.xy; // full-res texel
    float3 acc = center.rgb; float wsum = 1;
    const int N = frame.z < 0.5 ? 10 : (frame.z > 1.5 ? 56 : 40);
    [loop] for (int k = 1; k < N; k++) {
        float r = sqrt((k + .5) / float(N)); float a = k * 2.39996;
        float2 o = float2(cos(a), sin(a)) * r * coc;
        float4 s = src0.SampleLevel(linearClamp, i.uv + o * px, 0);
        float sc = cocAt(i.uv + o * px, s.a);
        float w = saturate(sc - r * coc + 1.0);
        acc += s.rgb * w; wsum += w;
    }
    return float4(acc / wsum, coc);
}

// ---------------------------------------------------------------- composite
float3 aces(float3 x) {
    // Narkowicz ACES fit.
    return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14));
}
float3 toSrgb(float3 c) { return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1 / 2.4) - 0.055; }

float4 PS_Composite(VO i) : SV_Target {
    float2 uv = i.uv;
    // Foreground actor wipe composite mode (frame.y > 0.5): premultiplied RGBA matte without vignette/bloom.
    if (frame.y > 0.5) {
        float4 raw = src0.SampleLevel(linearClamp, uv, 0);
        float a = saturate(raw.a);
        if (a < 1e-4) return float4(0, 0, 0, 0);
        float3 c = raw.rgb / a;
        c *= grade0.x;
        c = aces(c);
        float luma = dot(c, float3(.2126, .7152, .0722));
        c = lerp(luma.xxx, c, grade1.x);
        c = saturate((c - .5) * grade1.y + .5);
        c = c * gain.rgb + lift.rgb * (1 - c);
        c = toSrgb(saturate(c));
        if (grade0.w > 0) {
            float g = hash12(i.pos.xy + frac(frame.x * 0.6180339) * 1000) - .5;
            c = saturate(c + g * grade0.w);
        }
        return float4(c * a, a);
    }
    float weave = dof.z;
    if (weave > 0) uv += (float2(hash12(float2(frame.x, 1.3)), hash12(float2(frame.x, 7.1))) - .5) * weave * texel.xy;
    float3 c = src0.SampleLevel(linearClamp, uv, 0).rgb;
    if (dof.x > 0) {
        float4 b = src2.SampleLevel(linearClamp, uv, 0);
        c = lerp(c, b.rgb, saturate(b.a / 1.5));
    }
    float3 bloom = src1.SampleLevel(linearClamp, uv, 0).rgb;
    c += bloom * grade0.y;
    c *= grade0.x;
    c = aces(c);
    // Grade.
    float luma = dot(c, float3(.2126, .7152, .0722));
    c = lerp(luma.xxx, c, grade1.x);
    c = saturate((c - .5) * grade1.y + .5);
    c = c * gain.rgb + lift.rgb * (1 - c);
    // Vignette.
    float2 d = (i.uv - .5) * float2(1.6, 1.0);
    c *= 1 - grade0.z * smoothstep(.3, 1.0, length(d));
    c = toSrgb(saturate(c));
    // Film grain (applied in display space).
    if (grade0.w > 0) {
        float g = hash12(i.pos.xy + frac(frame.x * 0.6180339) * 1000) - .5;
        c += g * grade0.w;
    }
    // Dither to avoid banding in the dark skies.
    c += (hash12(i.pos.xy * 1.37 + grade1.w) - .5) / 255;
    return float4(c, 1);
}

// ---------------------------------------------------------------- transitions (PS_Blend)
static const float PI = 3.14159265;

float2 hash22(float2 p) {
    float3 p3 = frac(float3(p.xyx) * float3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.xx + p3.yz) * p3.zy);
}

float vnoise2(float2 p) {
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(hash12(i), hash12(i + float2(1, 0)), f.x),
                lerp(hash12(i + float2(0, 1)), hash12(i + float2(1, 1)), f.x), f.y);
}

float fbm2(float2 p) {
    float s = 0.0, a = 0.5;
    [unroll] for (int k = 0; k < 4; k++) {
        s += a * vnoise2(p);
        p = float2(p.x * 1.62 - p.y * 1.24, p.x * 1.24 + p.y * 1.62) + float2(13.7, 7.1);
        a *= 0.5;
    }
    return s;
}

// Ridged Voronoi + FBM for branching frost crystals and ice ferns.
float2 voronoiFrost(float2 p) {
    float2 ip = floor(p), fp = frac(p);
    float d1 = 8.0, d2 = 8.0;
    [loop] for (int y = -1; y <= 1; y++) {
        [loop] for (int x = -1; x <= 1; x++) {
            float2 g = float2(x, y);
            float2 o = hash22(ip + g);
            float2 r = g + o - fp;
            float dd = dot(r, r);
            if (dd < d1) { d2 = d1; d1 = dd; }
            else if (dd < d2) { d2 = dd; }
        }
    }
    float edge = saturate(1.0 - smoothstep(0.0, 0.22, sqrt(d2) - sqrt(d1)));
    float cell = sqrt(d1);
    return float2(edge, cell);
}

float glitterMask(float2 p, float t, float seed) {
    float2 ip = floor(p), fp = frac(p);
    float2 h = hash22(ip + seed * 0.37);
    float h1 = hash12(ip * 1.7 + seed * 0.91);
    float d = length(fp - (0.2 + 0.6 * h));
    float dotSpark = smoothstep(0.28, 0.0, d);
    float tw = 0.5 + 0.5 * sin(t * 28.0 + h1 * 90.0);
    return step(0.84, h1) * dotSpark * pow(max(tw, 0.0), 2.5);
}

// Tiled parallax snow layer in aspect-corrected UV space.
float snowLayer(float2 p, float scale, float2 vel, float t, float density, float seed, bool mini, float stretchAmt) {
    float2 q = p * scale - vel * t;
    float2 ip = floor(q), fp = frac(q);
    float acc = 0.0;
    float2 vDir = normalize(vel + float2(1e-4, 1e-4));
    [loop] for (int y = -1; y <= 1; y++) {
        [loop] for (int x = -1; x <= 1; x++) {
            float2 cell = ip + float2(x, y);
            float2 h = hash22(cell + seed * 1.13);
            float h2 = hash12(cell * 1.7 + seed * 3.1);
            if (h2 > density) continue;
            float2 sway = float2(sin(t * (2.5 + h.x * 3.0) + h.y * 20.0) * 0.14, 0.0);
            float2 c = float2(x, y) + 0.15 + 0.7 * h + sway - fp;
            if (!mini && stretchAmt > 0.01) {
                float along = dot(c, vDir);
                c -= vDir * along * (1.0 - 1.0 / (1.0 + stretchAmt));
            }
            float rad = (mini ? 0.16 : 0.13) * (0.55 + 0.85 * h.x);
            float d = length(c) / rad;
            float flake = mini ? smoothstep(1.05, 0.45, d) : exp(-d * d * 2.2) * smoothstep(1.25, 0.2, d);
            acc += flake * (0.65 + 0.35 * h.y);
        }
    }
    return saturate(acc);
}

// 1: Whiteout Snowfall Surge (§2.1)
float3 trWhiteout(float2 uv, float t, float seed, float aspect, bool mini) {
    float env = pow(saturate(sin(PI * t)), 1.35);
    float peak = smoothstep(0.28, 0.50, t) * (1.0 - smoothstep(0.50, 0.72, t));
    float swap = smoothstep(0.42, 0.58, t);

    float windSign = hash12(float2(seed, 1.3)) > 0.5 ? 1.0 : -1.0;
    float windStr = 0.55 + 0.40 * hash12(float2(seed, 2.7));
    float2 wind = float2(windSign * windStr * (0.45 + 0.95 * env), -0.65 - 0.65 * env);

    // Slight wind-shear blur on scene beneath peak blizzard.
    float2 blurOff = float2(windSign * 0.008 * env, 0.0);
    float3 a = src0.SampleLevel(linearClamp, uv, 0).rgb * 0.5
             + src0.SampleLevel(linearClamp, uv + blurOff, 0).rgb * 0.25
             + src0.SampleLevel(linearClamp, uv - blurOff, 0).rgb * 0.25;
    float3 b = src1.SampleLevel(linearClamp, uv, 0).rgb * 0.5
             + src1.SampleLevel(linearClamp, uv + blurOff, 0).rgb * 0.25
             + src1.SampleLevel(linearClamp, uv - blurOff, 0).rgb * 0.25;
    float3 scene = lerp(a, b, swap);

    // Tint whiteout haze toward average sky luminance of src0 and src1 (smoothed gently across the fade).
    float3 skyA = 0.5 * (src0.SampleLevel(linearClamp, float2(0.25, 0.12), 0).rgb + src0.SampleLevel(linearClamp, float2(0.75, 0.12), 0).rgb);
    float3 skyB = 0.5 * (src1.SampleLevel(linearClamp, float2(0.25, 0.12), 0).rgb + src1.SampleLevel(linearClamp, float2(0.75, 0.12), 0).rgb);
    float skyLum = dot(lerp(skyA, skyB, smoothstep(0.15, 0.85, t)), float3(0.2126, 0.7152, 0.0722));
    float3 hazeCol = lerp(float3(0.76, 0.84, 0.94), float3(0.96, 0.95, 0.92), smoothstep(0.14, 0.58, skyLum));
    float3 flakeCol = lerp(float3(0.90, 0.94, 1.00), float3(1.00, 0.99, 0.97), smoothstep(0.14, 0.58, skyLum));

    float2 p = uv * float2(aspect, 1.0);
    // Swirling snow cloud veil
    float cloud = fbm2(p * 2.4 - wind * t * 1.15 + seed * 0.17);
    float cloud2 = fbm2(p * 5.2 - wind * t * 1.9 + seed * 0.41);
    float veil = saturate(env * (0.58 + 0.55 * cloud) + peak * (0.48 + 0.22 * cloud2));
    if (mini) {
        float grain = (hash12(floor(uv * texel.zw * 0.5) + floor(t * 38.4)) - 0.5) * 0.06;
        hazeCol += grain;
    }

    // 3 parallax depth layers of procedural snow
    float dens = saturate(0.18 + 0.82 * env);
    float s0 = snowLayer(p, 26.0, wind * 1.0, t * 2.6, dens * 0.90, seed + 1.0, mini, 0.45 * env);
    float s1 = snowLayer(p, 14.0, wind * 1.8, t * 2.6, dens * 0.85, seed + 5.3, mini, 0.75 * env);
    float s2 = snowLayer(p, 6.8,  wind * 2.9, t * 2.6, dens * 0.70, seed + 11.7, mini, 1.10 * env);

    float3 col = lerp(scene, hazeCol, saturate(veil * 0.96));
    col = lerp(col, flakeCol, saturate(s0 * 0.45 * env));
    col = lerp(col, flakeCol, saturate(s1 * 0.72 * env));
    col = lerp(col, flakeCol * 1.03, saturate(s2 * 0.92 * pow(env, 0.75)));
    return saturate(col);
}

// 2: Frost Wipe — Crystallize & Defrost (§2.2)
float3 trFrostWipe(float2 uv, float t, float seed, float aspect, bool mini) {
    float2 p = uv * float2(aspect, 1.0);
    // Directional sweep angle (L->R, R->L, or gentle diagonal)
    float hDir = hash12(float2(seed, 3.1));
    float baseAng = (hDir > 0.5 ? 0.0 : PI) + (hash12(float2(seed, 5.7)) - 0.5) * 0.75;
    float2 dir = float2(cos(baseAng), sin(baseAng));
    float2 cUv = (uv - 0.5) * float2(1.0, 0.75);
    float w = dot(cUv, dir) + 0.5;

    // Multi-octave organic branching frost ferns (feathered ridged FBM + fine crystal facets)
    float fb1 = fbm2(p * 6.5 + seed * 0.19);
    float fb2 = fbm2(p * 16.0 + float2(fb1 * 1.4, -fb1 * 1.1) + seed * 0.47);
    float2 vf2 = voronoiFrost(p * 22.0 + float2(fb1, fb2) * 0.8 + seed * 0.73);
    float fern1 = 1.0 - abs(fb1 * 2.0 - 1.0);
    float fern2 = 1.0 - abs(fb2 * 2.0 - 1.0);
    float ridge = saturate(pow(max(fern1, 0.0), 2.0) * 0.45 + pow(max(fern2, 0.0), 2.2) * 0.40 + vf2.x * 0.28);
    float noisePerturb = (fb1 - 0.5) * 0.30 + (fb2 - 0.5) * 0.12;

    // Gradient for glass refraction
    float eps = 0.012;
    float nX = fbm2((p + float2(eps, 0)) * 6.5 + seed * 0.19) - fb1;
    float nY = fbm2((p + float2(0, eps)) * 6.5 + seed * 0.19) - fb1;
    float2 refractOff = float2(nX, nY) * (mini ? 0.10 : 0.14);

    float sweep = lerp(-0.34, 1.34, smoothstep(0.0, 1.0, t));
    float d = (w + noisePerturb) - sweep;

    // Swap src0 -> src1 inside the opaque frosted core
    float swap = smoothstep(0.03, -0.05, d);

    // Frosted band strength (peaks around d = 0)
    float advanceFern = smoothstep(0.24, 0.02, d) * smoothstep(-0.08, 0.04, d);
    float frostBand = exp(-pow((d - 0.01) / 0.115, 2.0));
    float meltRim = exp(-pow((d + 0.15) / 0.065, 2.0));

    // Refracted & frosted glass blur inside the frost band
    float2 ruv = saturate(uv + refractOff * (frostBand + advanceFern * 0.5));
    float2 bStep = texel.xy * (5.5 * frostBand + 1.8 * advanceFern);
    float3 sA = (src0.SampleLevel(linearClamp, ruv, 0).rgb * 2.0
               + src0.SampleLevel(linearClamp, saturate(ruv + float2(bStep.x, 0)), 0).rgb
               + src0.SampleLevel(linearClamp, saturate(ruv - float2(bStep.x, 0)), 0).rgb
               + src0.SampleLevel(linearClamp, saturate(ruv + float2(0, bStep.y)), 0).rgb
               + src0.SampleLevel(linearClamp, saturate(ruv - float2(0, bStep.y)), 0).rgb) / 6.0;
    float3 sB = (src1.SampleLevel(linearClamp, ruv, 0).rgb * 2.0
               + src1.SampleLevel(linearClamp, saturate(ruv + float2(bStep.x, 0)), 0).rgb
               + src1.SampleLevel(linearClamp, saturate(ruv - float2(bStep.x, 0)), 0).rgb
               + src1.SampleLevel(linearClamp, saturate(ruv + float2(0, bStep.y)), 0).rgb
               + src1.SampleLevel(linearClamp, saturate(ruv - float2(0, bStep.y)), 0).rgb) / 6.0;
    float3 base = lerp(sA, sB, swap);

    // Desaturate ahead of frost into cool icy blue
    float lum = dot(base, float3(0.2126, 0.7152, 0.0722));
    float3 icy = lerp(base, lerp(lum.xxx, float3(0.76, 0.89, 0.99), 0.45), saturate(advanceFern * 0.65 + frostBand * 0.5));

    // Branching frost crystal cover (silky frosted glass + delicate fern tips)
    float fernCover = saturate(advanceFern * smoothstep(0.28, 0.72, ridge));
    float glassOpacity = saturate(frostBand * (0.76 + 0.20 * ridge) + fernCover * 0.52);
    float3 frostCol = lerp(float3(0.80, 0.90, 0.98), float3(0.95, 0.98, 1.00), saturate(ridge * 0.85 + 0.15 * fb2));
    float3 col = lerp(icy, frostCol, glassOpacity);

    // Specular ice ridge glints (and mica glitter in Miniature)
    float spec = pow(saturate(ridge), 2.5) * (frostBand + fernCover * 0.6) * 0.36;
    if (mini) {
        float mica = glitterMask(p * 55.0, t, seed) * (frostBand + advanceFern * 0.5);
        col += float3(0.95, 0.98, 1.0) * mica * 0.75;
    }
    col += float3(0.88, 0.96, 1.0) * spec;

    // Warm condensation sheen along the defrost trailing line
    col += float3(1.0, 0.90, 0.72) * meltRim * (0.14 + 0.16 * ridge);
    return saturate(col);
}

// 3: Christmas Bokeh Defocus Bloom (§5)
float3 sampleBokeh(Texture2D<float4> tex, float2 uv, float radiusPx) {
    float3 res = tex.SampleLevel(linearClamp, uv, 0).rgb;
    if (radiusPx >= 0.35) {
        float3 acc = 0;
        float wsum = 0;
        const int N = 18;
        [loop] for (int k = 0; k < N; k++) {
            float r = sqrt((k + 0.5) / N);
            float a = k * 2.399963;
            float2 off = float2(cos(a), sin(a)) * r * radiusPx * texel.xy;
            float3 s = tex.SampleLevel(linearClamp, saturate(uv + off), 0).rgb;
            float lum = dot(s, float3(0.2126, 0.7152, 0.0722));
            float w = 1.0 + 3.2 * lum * lum * lum;
            acc += s * w;
            wsum += w;
        }
        res = acc / max(wsum, 1e-4);
    }
    return res;
}

float3 trBokeh(float2 uv, float t, float seed, float aspect, bool mini) {
    float env = sin(PI * t);
    float blur = env * env;
    float swap = smoothstep(0.32, 0.68, t);
    float rad = blur * (mini ? 16.0 : 21.0) * (texel.z / 1280.0);

    float3 a = sampleBokeh(src0, uv, rad * (1.0 - 0.25 * swap));
    float3 b = sampleBokeh(src1, uv, rad * (0.75 + 0.25 * swap));
    float3 col = lerp(a, b, swap);

    // Layered festive fairy-light bokeh discs (warm gold, red, cream, pine green)
    float2 p = uv * float2(aspect, 1.0);
    float3 orbs = 0;
    [loop] for (int layer = 0; layer < 2; layer++) {
        float sc = layer == 0 ? 4.8 : 8.5;
        float2 drift = float2(layer == 0 ? 0.18 : -0.24, -0.14) * t;
        float2 q = p * sc + drift + float2(seed * (0.31 + layer * 0.43), seed * 0.19);
        float2 ip = floor(q), fp = frac(q);
        [loop] for (int y = -1; y <= 1; y++) {
            [loop] for (int x = -1; x <= 1; x++) {
                float2 cell = ip + float2(x, y);
                float2 h = hash22(cell + seed * 0.71 + layer * 19.3);
                float h3 = hash12(cell * 2.3 + layer * 7.1);
                if (h3 > 0.52) continue;
                float2 d = float2(x, y) + 0.15 + 0.7 * h - fp;
                float radOrb = (0.20 + 0.30 * h.x) * (0.35 + 0.75 * env);
                float dist = length(d) / max(radOrb, 1e-3);
                float disc = mini ? smoothstep(1.03, 0.82, dist) * (0.70 + 0.30 * smoothstep(0.55, 0.92, dist))
                                  : smoothstep(1.08, 0.55, dist) * (0.58 + 0.42 * smoothstep(0.45, 0.88, dist));
                float3 palette = h.y < 0.40 ? float3(1.00, 0.78, 0.34)
                               : h.y < 0.65 ? float3(0.95, 0.24, 0.20)
                               : h.y < 0.85 ? float3(1.00, 0.94, 0.80)
                                            : float3(0.24, 0.78, 0.42);
                float twinkle = 0.75 + 0.25 * sin(t * 10.0 + h.x * 40.0);
                orbs += palette * disc * twinkle * (layer == 0 ? 0.36 : 0.24);
            }
        }
    }
    col = 1.0 - (1.0 - col) * (1.0 - saturate(orbs * blur * 1.15));
    if (mini) col += float3(1.0, 0.92, 0.72) * glitterMask(p * 46.0, t, seed) * blur * 0.45;
    return saturate(col);
}

// 4: Candlelight Ember Dissolve (§5)
float3 trEmber(float2 uv, float t, float seed, float aspect, bool mini) {
    float3 a = src0.SampleLevel(linearClamp, uv, 0).rgb;
    float3 b = src1.SampleLevel(linearClamp, uv, 0).rgb;
    float lumA = dot(a, float3(0.2126, 0.7152, 0.0722));
    float2 p = uv * float2(aspect, 1.0);
    float n = fbm2(p * 6.0 + seed * 0.23);

    // Dark areas fade first; bright practical lights linger like embers.
    float key = saturate(lumA * 0.78 + n * 0.22);
    float progress = t * 1.48 - 0.16;
    float mixAB = smoothstep(key - 0.22, key + 0.22, progress);

    // Warm candlelight glow on lingering highlights of src0
    float linger = smoothstep(0.32, 0.82, lumA) * sin(PI * t) * (1.0 - mixAB * 0.65);
    float edgeGlow = exp(-pow((progress - key) / 0.14, 2.0)) * sin(PI * t);
    float3 col = lerp(a, b, mixAB);
    col += float3(1.0, 0.56, 0.18) * (edgeGlow * (0.28 + 0.42 * lumA) + linger * 0.32);

    // Rising floating ember sparks
    float env = pow(saturate(sin(PI * t)), 1.1);
    float3 sparks = 0;
    [loop] for (int layer = 0; layer < 2; layer++) {
        float sc = layer == 0 ? 11.0 : 21.0;
        float2 q = p * sc + float2(sin(t * 2.2 + layer) * 0.3, t * (2.6 + layer * 1.5)) + seed * 0.41;
        float2 ip = floor(q), fp = frac(q);
        [loop] for (int y = -1; y <= 1; y++) {
            [loop] for (int x = -1; x <= 1; x++) {
                float2 cell = ip + float2(x, y);
                float2 h = hash22(cell + seed * 1.7 + layer * 13.0);
                if (hash12(cell * 3.1 + layer) > 0.34) continue;
                float2 c = float2(x, y) + 0.2 + 0.6 * h - fp;
                c.x += sin(t * 6.0 + h.y * 25.0) * 0.14;
                float rad = (mini ? 0.13 : 0.10) * (0.5 + 0.7 * h.x);
                float d = length(c) / rad;
                float g = mini ? smoothstep(1.0, 0.3, d) : exp(-d * d * 2.6);
                float flick = 0.6 + 0.4 * sin(t * 18.0 + h.x * 50.0);
                sparks += lerp(float3(1.0, 0.42, 0.08), float3(1.0, 0.88, 0.45), h.y) * g * flick;
            }
        }
    }
    col += sparks * env * 0.85;
    return saturate(col);
}

// 5: Postcard Slide-In / Deck Shuffle (§5)
float3 trSlideIn(float2 uv, float t, float seed, float aspect, bool mini) {
    float dir = hash12(float2(seed, 3.7)) > 0.5 ? 1.0 : -1.0;
    float s = smoothstep(0.0, 1.0, t);
    s = lerp(s, 1.0 - pow(saturate(1.0 - t), 3.0), 0.35);

    // Outgoing postcard gently recedes a touch underneath
    float rec = 1.0 - 0.025 * s;
    float2 uv0 = (uv - 0.5) / rec + 0.5;
    float3 col0 = src0.SampleLevel(linearClamp, saturate(uv0), 0).rgb * (1.0 - 0.14 * s);

    // Incoming postcard slides in from side with 1.8 deg tilt that settles square
    float offsetX = dir * (1.08 * (1.0 - s));
    float ang = -dir * (1.9 * PI / 180.0) * sin(PI * t) * (1.0 - 0.45 * s);
    float ca = cos(ang), sa = sin(ang);
    float2 rel = (uv - float2(0.5 + offsetX, 0.5)) * float2(aspect, 1.0);
    float2 rot = float2(rel.x * ca - rel.y * sa, rel.x * sa + rel.y * ca);
    float2 p1 = rot / float2(aspect, 1.0) + 0.5;

    // Soft drop shadow cast by incoming postcard onto src0
    float2 sd = max(abs(p1 - 0.5) - 0.5, 0.0) * float2(aspect, 1.0);
    float outsideDist = length(sd);
    float shadow = exp(-outsideDist * 26.0) * 0.52 * (1.0 - smoothstep(0.92, 1.0, t));
    float3 result = col0 * (1.0 - shadow);

    if (p1.x >= 0.0 && p1.x <= 1.0 && p1.y >= 0.0 && p1.y <= 1.0) {
        // Cream cardstock border (~3 px, thicker in Miniature), smoothly retracting to 0 at end
        float borderFade = 1.0 - smoothstep(0.86, 1.0, t);
        float pxW = (mini ? 5.0 : 3.5) * borderFade;
        float2 bUV = pxW * texel.xy;
        bool inBorder = p1.x < bUV.x || p1.x > 1.0 - bUV.x || p1.y < bUV.y || p1.y > 1.0 - bUV.y;
        float3 cardCol = float3(0.95, 0.92, 0.85);
        if (mini) cardCol *= 0.96 + 0.08 * vnoise2(p1 * float2(aspect, 1.0) * 90.0);
        float2 inner = (p1 - bUV) / max(1.0 - 2.0 * bUV, float2(1e-3, 1e-3));
        result = inBorder ? cardCol : src1.SampleLevel(linearClamp, saturate(inner), 0).rgb;
    }
    return result;
}

// 6: Golden Starburst / Bethlehem Iris (§5)
float3 trStarburst(float2 uv, float t, float seed, float aspect, bool mini) {
    float3 a = src0.SampleLevel(linearClamp, uv, 0).rgb;
    float3 b = src1.SampleLevel(linearClamp, uv, 0).rgb;
    float2 c = float2(0.5 + (hash12(float2(seed, 4.1)) - 0.5) * 0.14,
                      0.44 + (hash12(float2(seed, 4.7)) - 0.5) * 0.10);
    float2 d = (uv - c) * float2(aspect, 1.0);
    float r = length(d);
    float ang = atan2(d.y, d.x) + t * 0.22;

    // Eight-pointed Bethlehem star metric (4 crisp cardinal rays + 4 diagonal secondary rays)
    float s1 = pow(abs(cos(ang * 2.0)), 6.0);
    float s2 = pow(abs(cos((ang + PI * 0.25) * 2.0)), 6.0);
    float shape = 0.62 + 0.58 * s1 + 0.36 * s2;
    float sr = r / shape;

    float R = pow(smoothstep(0.0, 1.0, t), 1.35) * 1.95;
    float feather = mini ? 0.035 : 0.085;
    float mask = smoothstep(R + feather, R - feather, sr);
    float3 col = lerp(a, b, mask);

    // Warm golden rim + radiating diffraction rays (fading cleanly once the star opens wide)
    float rim = exp(-pow((sr - R) / (mini ? 0.045 : 0.075), 2.0)) * sin(PI * t);
    float rayFade = smoothstep(0.0, 0.22, t) * smoothstep(0.68, 0.36, t);
    float rays = (0.25 + 0.75 * max(s1, s2 * 0.85)) * exp(-r * 2.4) * rayFade;
    float3 gold = float3(1.00, 0.84, 0.40);
    col += gold * (rim * 0.75 + rays * 0.50);
    if (mini) {
        float gl = glitterMask(uv * float2(aspect, 1.0) * 58.0, t, seed) * rim;
        col += float3(1.0, 0.96, 0.78) * gl * 0.85;
    }
    return saturate(col);
}

// 7: Storybook Page Turn (§5)
float3 trPageTurn(float2 uv, float t, float seed, float aspect, bool mini) {
    float dir = hash12(float2(seed, 6.3)) > 0.5 ? 1.0 : -1.0;
    float x = dir > 0.0 ? (1.0 - uv.x) : uv.x;
    // Slight diagonal corner lift
    float tilt = (uv.y - 0.5) * 0.075 * sin(PI * t);
    float xt = x + tilt;

    float R = 0.095 + 0.03 * sin(PI * t);
    float cx = lerp(-R - 0.04, 1.0 + R + 0.06, smoothstep(0.0, 1.0, t));
    float dx = xt - cx;

    float3 b = src1.SampleLevel(linearClamp, uv, 0).rgb;
    if (dx < -R) {
        // Uncovered incoming page with soft cast shadow from the curled edge
        float sh = exp((dx + R) * 11.0) * 0.42 * sin(PI * t);
        return b * (1.0 - sh);
    }
    if (dx > R) {
        // Flat outgoing page ahead of the curl, with subtle crease shade approaching the fold
        float3 a = src0.SampleLevel(linearClamp, uv, 0).rgb;
        float crease = exp(-(dx - R) * 18.0) * 0.14 * sin(PI * t);
        return a * (1.0 - crease);
    }

    // On the cylindrical curl [-R, +R]
    float uCyl = clamp(dx / R, -1.0, 1.0);
    float phi = asin(uCyl);
    float shade = 0.80 + 0.20 * cos(phi);
    float spec = pow(saturate(cos(phi)), 6.0) * 0.14;

    // Back-face of turning page curls back over onto the uncovered side (dx < 0)
    float xBack = cx - R * (PI + phi);
    float uBack = dir > 0.0 ? (1.0 - (xBack - tilt)) : (xBack - tilt);
    if (dx < 0.0 && cx > 0.02 && cx < 1.02) {
        float3 paper = float3(0.93, 0.89, 0.81);
        if (mini) paper *= 0.94 + 0.12 * fbm2(uv * float2(aspect, 1.0) * 32.0);
        float3 ghost = (uBack >= 0.0 && uBack <= 1.0) ? src0.SampleLevel(linearClamp, float2(saturate(uBack), uv.y), 0).rgb : paper;
        float curlLight = 0.72 + 0.28 * cos(phi);
        float3 backCol = lerp(paper, ghost, 0.14) * curlLight + spec * 0.75;
        return saturate(backCol);
    }

    // Front curved surface of outgoing page
    float xFront = cx + R * phi;
    float uFront = dir > 0.0 ? (1.0 - (xFront - tilt)) : (xFront - tilt);
    if (uFront >= 0.0 && uFront <= 1.0) {
        float3 a = src0.SampleLevel(linearClamp, float2(saturate(uFront), uv.y), 0).rgb;
        return saturate(a * shade + spec * 0.4);
    }
    return b;
}

// 8: Gift-Wrap Ribbon Unwrap (§5)
float3 trRibbon(float2 uv, float t, float seed, float aspect, bool mini) {
    bool vertical = hash12(float2(seed, 8.1)) > 0.35;
    float coord = vertical ? abs(uv.x - 0.5) : abs(uv.y - 0.5);
    float along = vertical ? uv.y : uv.x;

    // Phase 1 (0..0.24): festive red & gold ribbon appears across the seam
    // Phase 2 (0.20..0.95): halves part cleanly from the center to unwrap src1
    float ribbonIn = smoothstep(0.0, 0.20, t);
    float open = smoothstep(0.18, 0.96, t) * 0.56;
    float wave = sin(along * PI * 3.0 + t * 5.0) * 0.008 * sin(PI * t);
    float d = coord - open + wave;

    float3 b = src1.SampleLevel(linearClamp, uv, 0).rgb;
    float ribW = (vertical ? 0.042 : 0.068) * ribbonIn;

    if (d < 0.0) {
        // Revealed src1 with soft drop shadow near the parting ribbon edge
        float sh = exp(d * 32.0) * 0.42 * (1.0 - smoothstep(0.88, 1.0, t));
        return b * (1.0 - sh);
    }

    // Shift src0 slightly outward with the unwrapping paper
    float2 uv0 = uv;
    if (vertical) uv0.x = saturate(uv.x + (uv.x < 0.5 ? open : -open) * 0.55);
    else          uv0.y = saturate(uv.y + (uv.y < 0.5 ? open : -open) * 0.55);
    float3 a = src0.SampleLevel(linearClamp, uv0, 0).rgb;

    if (d < ribW && ribW > 1e-4) {
        float u = d / ribW;
        float silk = 0.84 + 0.16 * sin(u * PI) + 0.08 * sin(along * 26.0 + t * 6.0);
        float3 redSatin = float3(0.72, 0.10, 0.15) * silk;
        float3 goldTrim = float3(0.95, 0.78, 0.32) * (0.88 + 0.12 * sin(along * 40.0));
        // Twin stitched gold borders along the crimson ribbon
        float goldEdge = smoothstep(0.16, 0.08, u) + smoothstep(0.84, 0.92, u)
                       + smoothstep(0.24, 0.21, abs(u - 0.5)) * 0.0;
        float3 rib = lerp(redSatin, goldTrim, saturate(goldEdge));
        if (mini) {
            float weave = 0.92 + 0.16 * sin(along * 180.0);
            rib *= weave;
            rib += float3(1.0, 0.92, 0.62) * glitterMask(uv * float2(aspect, 1.0) * 65.0, t, seed) * 0.60;
        }
        return saturate(rib);
    }

    // Subtle shadow right next to the ribbon band on src0
    float ribSh = exp(-(d - ribW) * 45.0) * 0.28 * ribbonIn;
    return a * (1.0 - ribSh);
}

// 9: Snow Globe Shake (§5)
float3 trSnowGlobe(float2 uv, float t, float seed, float aspect, bool mini) {
    float env = sin(PI * t);
    float env2 = env * env;
    float swap = smoothstep(0.38, 0.62, t);

    // Brief shake jitter + glass-dome barrel refraction toward edges
    float shake = sin(t * 26.0 + seed) * 0.005 * env2;
    float2 q = (uv - 0.5) * float2(aspect, 1.0);
    float r = length(q);
    float2 refrUv = uv + (uv - 0.5) * (r * r * 0.075 * env) + float2(shake, shake * 0.35);

    float3 a = src0.SampleLevel(linearClamp, saturate(refrUv), 0).rgb;
    float3 b = src1.SampleLevel(linearClamp, saturate(refrUv), 0).rgb;
    float3 col = lerp(a, b, swap);

    // Swirling snow vortex inside the dome
    float swirlAng = (1.6 * env + 0.55 * t) * (hash12(float2(seed, 9.1)) > 0.5 ? 1.0 : -1.0);
    float cs = cos(swirlAng), sn = sin(swirlAng);
    float2 sp = float2(q.x * cs - q.y * sn, q.x * sn + q.y * cs);
    float dens = saturate(0.25 + 0.75 * env);
    float f0 = snowLayer(sp, 18.0, float2(0.5, -0.9), t * 2.2, dens, seed + 2.1, mini, 0.5 * env);
    float f1 = snowLayer(q + float2(0, t * 0.25), 9.5, float2(-0.7, -1.3), t * 2.2, dens * 0.85, seed + 8.4, mini, 0.7 * env);

    // Glass dome edge tint, specular highlight arc, and subtle curved vignette
    float domeRim = smoothstep(0.68, 1.18, r) * env;
    float specArc = smoothstep(0.55, 0.92, r) * smoothstep(1.18, 0.86, r)
                  * smoothstep(0.2, 0.85, dot(normalize(q + 1e-4), normalize(float2(-0.65, -0.75)))) * env;
    col = lerp(col, col * float3(0.82, 0.89, 0.98), domeRim * 0.55);
    col = lerp(col, float3(0.95, 0.97, 1.0), saturate((f0 * 0.65 + f1 * 0.85) * env2 * 1.15));
    col += float3(0.88, 0.95, 1.0) * specArc * (mini ? 0.32 : 0.42);
    return saturate(col);
}

// 10: Match-Cut Object Zoom — Tier 1 Screen-Space Anchor Zoom (§3.1)
float3 sampleRadialZoom(Texture2D<float4> tex, float2 uv, float2 anchor, float zoom, float blurAmt, float aspect) {
    float2 zUv = anchor + (uv - anchor) / max(zoom, 1.0);
    float3 res = tex.SampleLevel(linearClamp, saturate(zUv), 0).rgb;
    if (blurAmt >= 0.0005) {
        float2 ray = (zUv - anchor);
        float edgeW = smoothstep(0.06, 0.55, length((uv - anchor) * float2(aspect, 1.0)));
        float2 stepV = ray * blurAmt * (0.35 + 0.65 * edgeW);
        float3 acc = res * 0.30;
        float wsum = 0.30;
        [loop] for (int k = 1; k <= 5; k++) {
            float f = float(k) / 5.0;
            float w = (1.0 - 0.55 * f) * 0.14;
            acc += tex.SampleLevel(linearClamp, saturate(zUv - stepV * f), 0).rgb * w;
            acc += tex.SampleLevel(linearClamp, saturate(zUv + stepV * f * 0.5), 0).rgb * (w * 0.65);
            wsum += w * 1.65;
        }
        res = acc / max(wsum, 1e-4);
    }
    return res;
}

float3 trMatchCut(float2 uv, float t, float seed, float aspect, bool mini) {
    float2 uv0 = saturate(transitionExtra.xy);
    float2 uv1 = saturate(transitionExtra.zw);

    // Phase 1 (0..0.50): exponential ease-in push-in onto anchor uv0
    // Phase 2 (0.42..0.58): fast luma-harmonized crossfade at peak magnification
    // Phase 3 (0.50..1.00): exponential ease-out pull-back from anchor uv1
    float u0 = smoothstep(0.0, 0.52, t);
    float u1 = 1.0 - smoothstep(0.48, 1.0, t);
    float zoom0 = exp(u0 * u0 * 1.32); // up to ~3.74x
    float zoom1 = exp(u1 * u1 * 1.32);

    float blur0 = u0 * u0 * (mini ? 0.14 : 0.22);
    float blur1 = u1 * u1 * (mini ? 0.14 : 0.22);

    float3 col0 = sampleRadialZoom(src0, uv, uv0, zoom0, blur0, aspect);
    float3 col1 = sampleRadialZoom(src1, uv, uv1, zoom1, blur1, aspect);

    // Gentle luma/temperature harmony bridge around the midpoint cut
    float cutEnv = exp(-pow((t - 0.5) / 0.13, 2.0));
    float3 avg0 = src0.SampleLevel(linearClamp, uv0, 0).rgb;
    float3 avg1 = src1.SampleLevel(linearClamp, uv1, 0).rgb;
    float3 midTone = 0.5 * (avg0 + avg1);
    col0 = lerp(col0, lerp(col0, midTone, 0.28), cutEnv);
    col1 = lerp(col1, lerp(col1, midTone, 0.28), cutEnv);

    float swap = smoothstep(0.43, 0.57, t);
    float3 col = lerp(col0, col1, swap);

    // Subtle optical bloom & shallow edge vignette peaking at the cut
    float2 d = (uv - 0.5) * float2(aspect, 1.0);
    float vig = smoothstep(0.42, 1.15, length(d));
    col *= 1.0 - vig * cutEnv * (mini ? 0.28 : 0.20);
    col += (midTone * 0.55 + float3(0.35, 0.30, 0.22)) * cutEnv * 0.14;
    if (mini) {
        float grain = (hash12(floor(uv * texel.zw * 0.5) + floor(t * 38.4) + seed) - 0.5) * 0.05 * cutEnv;
        col += grain;
    }
    return saturate(col);
}

// 11..16: Full-screen 3D Foreground Actor Wipes (§4)
float3 trActorWipe(float2 uv, float t, float seed, float aspect, bool mini, int tid) {
    float wipeEdgeX = transitionExtra.x;
    float dir = transitionExtra.y >= 0.0 ? 1.0 : -1.0;
    float soft = max(transitionExtra.z, 0.035);
    bool isSanta = (tid == 13);
    bool isOwl = (tid == 16);

    float2 p = uv * float2(aspect, 1.0);
    // Organic billowing snow-curtain wave along the trailing wipe line
    float wave = (fbm2(float2(uv.y * 4.5 + seed * 0.21, t * 1.35)) - 0.5) * (isOwl ? 0.045 : 0.065);
    float diag = isOwl ? (uv.y - 0.5) * 0.26 * dir : (isSanta ? -(uv.y - 0.5) * 0.14 * dir : 0.0);
    float edge = wipeEdgeX + wave + diag;

    float reveal = dir > 0.0 ? smoothstep(edge + soft, edge - soft, uv.x)
                             : smoothstep(edge - soft, edge + soft, uv.x);
    if (t <= 0.01) reveal = 0.0;
    if (t >= 0.99) reveal = 1.0;

    float3 a = src0.SampleLevel(linearClamp, uv, 0).rgb;
    float3 b = src1.SampleLevel(linearClamp, uv, 0).rgb;
    float3 bg = lerp(a, b, reveal);

    // Kick-up snow spray / golden stardust trail along the wipe boundary
    float edgeDist = abs(uv.x - edge);
    float trailEnv = sin(PI * t);
    float trailBand = exp(-pow(edgeDist / (soft * 1.45), 2.0)) * trailEnv;
    float wakeSide = dir > 0.0 ? smoothstep(edge + soft * 0.5, edge - soft * 1.8, uv.x)
                               : smoothstep(edge - soft * 0.5, edge + soft * 1.8, uv.x);
    float wakeBand = exp(-pow(edgeDist / (soft * 2.4), 2.0)) * wakeSide * trailEnv;
    float groundW = (isOwl || isSanta) ? 0.85 : (0.35 + 0.65 * smoothstep(0.10, 0.85, uv.y));

    float sprayCloud = fbm2(p * 6.5 - float2(dir * t * 2.8, -t * 0.6) + seed * 0.37);
    float sprayFlakes = snowLayer(p, 16.0, float2(dir * 2.4, -0.7), t * 2.5, 0.72, seed + 4.2, mini, 0.65);

    if (isSanta) {
        // Golden stardust & snow-ribbon sparkle trail streaming off Santa's runners (§4.3)
        float3 gold = lerp(float3(1.00, 0.86, 0.42), float3(1.00, 0.96, 0.82), sprayCloud);
        float gl1 = glitterMask(p * 34.0 - float2(dir * t * 6.0, 0.0), t * 1.5, seed + 1.1);
        float gl2 = glitterMask(p * 62.0 - float2(dir * t * 9.0, 0.0), t * 2.0, seed + 5.7);
        bg = lerp(bg, gold, saturate(trailBand * (0.28 + 0.32 * sprayCloud)));
        bg += float3(1.00, 0.90, 0.48) * (gl1 * 0.95 + gl2 * 0.70 + sprayFlakes * 0.45) * (trailBand + wakeBand) * 1.25;
    } else {
        float3 snowCol = mini ? float3(0.96, 0.97, 0.99) : float3(0.90, 0.94, 0.99);
        bg = lerp(bg, snowCol, saturate(trailBand * (0.22 + 0.34 * sprayCloud) * groundW));
        bg = lerp(bg, snowCol * 1.04, saturate(sprayFlakes * (trailBand + wakeBand * 0.85) * groundW * 0.85));
    }

    // Foreground 3D actor from wipeTex (premultiplied sRGB + MSAA alpha)
    float4 wipe = src2.SampleLevel(linearClamp, uv, 0);
    if (!mini) {
        // Mild near-lens directional motion blur in Storybook 3D
        float2 mb = float2(dir * 0.0028 * trailEnv, 0.0);
        float4 wL = src2.SampleLevel(linearClamp, saturate(uv - mb), 0);
        float4 wR = src2.SampleLevel(linearClamp, saturate(uv + mb), 0);
        wipe = wipe * 0.56 + (wL + wR) * 0.22;
    }
    float3 col = bg * (1.0 - saturate(wipe.a)) + wipe.rgb;

    // Light touch of snow spray / stardust overlapping the actor's trailing silhouette for depth integration
    if (isSanta) {
        float glFg = glitterMask(p * 42.0 - float2(dir * t * 7.0, 0.0), t * 1.8, seed + 9.3);
        col += float3(1.0, 0.92, 0.55) * glFg * trailBand * 0.55;
    } else {
        col = lerp(col, float3(0.94, 0.96, 1.0), saturate(sprayFlakes * trailBand * groundW * 0.35));
    }
    return saturate(col);
}

float quantizeProgress(float tRaw, bool mini) {
    tRaw = saturate(tRaw);
    if (!mini || tRaw >= 0.9999) return tRaw;
    const float steps = 38.0; // ~12 fps on twos across 3.2 s, exact endpoints 0.0 and 1.0
    return floor(tRaw * steps + 0.0001) / steps;
}

// ---------------------------------------------------------------- FSR-style spatial upsampling (EASU + RCAS)
// Edge-Adaptive Spatial Upsampling + Robust Contrast-Adaptive Sharpening:
//   grade0.z == 0: exact baseline SampleLevel (Medium)
//   grade0.z == 1: directional edge-adaptive Lanczos2 upscaling + RCAS (Low / sub-native scales)
//   grade0.z == 2: native 5-tap RCAS optical crispness (High)
float lumaFast(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }

float easuTapWeight(float2 d, float2 dir, float2 stretch) {
    float2 r = float2(dot(d, dir), dot(d, float2(-dir.y, dir.x))) * stretch;
    float d2 = min(dot(r, r), 4.0);
    // Smooth windowed Lanczos2 approximation without ringing outside local clamp box.
    float w1 = (25.0 / 16.0 * (0.4 * d2 - 1.0) * (0.4 * d2 - 1.0) - (25.0 / 16.0 - 1.0));
    float w2 = (1.0 - 0.25 * d2);
    return w1 * w2 * w2;
}

float3 sampleEasu(Texture2D<float4> tex, float2 uv) {
    float2 pos = uv * texel.zw - 0.5;
    float2 baseP = floor(pos);
    float2 f = pos - baseP;
    float2 tc0 = (baseP + 0.5) * texel.xy;

    // 12-tap cross-neighborhood around the 2x2 interpolation footprint.
    float3 b = tex.SampleLevel(linearClamp, tc0 + float2( 0, -1) * texel.xy, 0).rgb;
    float3 c = tex.SampleLevel(linearClamp, tc0 + float2( 1, -1) * texel.xy, 0).rgb;
    float3 e = tex.SampleLevel(linearClamp, tc0 + float2(-1,  0) * texel.xy, 0).rgb;
    float3 f0= tex.SampleLevel(linearClamp, tc0 + float2( 0,  0) * texel.xy, 0).rgb;
    float3 g = tex.SampleLevel(linearClamp, tc0 + float2( 1,  0) * texel.xy, 0).rgb;
    float3 h = tex.SampleLevel(linearClamp, tc0 + float2( 2,  0) * texel.xy, 0).rgb;
    float3 i = tex.SampleLevel(linearClamp, tc0 + float2(-1,  1) * texel.xy, 0).rgb;
    float3 j = tex.SampleLevel(linearClamp, tc0 + float2( 0,  1) * texel.xy, 0).rgb;
    float3 k = tex.SampleLevel(linearClamp, tc0 + float2( 1,  1) * texel.xy, 0).rgb;
    float3 l = tex.SampleLevel(linearClamp, tc0 + float2( 2,  1) * texel.xy, 0).rgb;
    float3 n = tex.SampleLevel(linearClamp, tc0 + float2( 0,  2) * texel.xy, 0).rgb;
    float3 o = tex.SampleLevel(linearClamp, tc0 + float2( 1,  2) * texel.xy, 0).rgb;

    float lb = lumaFast(b), lc = lumaFast(c);
    float le = lumaFast(e), lf = lumaFast(f0), lg = lumaFast(g), lh = lumaFast(h);
    float li = lumaFast(i), lj = lumaFast(j),  lk = lumaFast(k), ll = lumaFast(l);
    float ln = lumaFast(n), lo = lumaFast(o);

    // Local edge gradient & anisotropy across the 2x2 quad.
    float2 grad = float2((lg - le) + (lk - li) + (lh - lf) + (ll - lj),
                         (lj - lb) + (lk - lc) + (ln - lf) + (lo - lg));
    float gLen = length(grad);
    float2 dir = gLen > 1e-4 ? float2(-grad.y, grad.x) / gLen : float2(1.0, 0.0);
    float edgeAmt = saturate(gLen * 2.2);
    float2 stretch = float2(lerp(1.0, 0.72, edgeAmt), lerp(1.0, 1.32, edgeAmt));

    float3 acc = 0; float wsum = 0;
    #define ACC_TAP(col, ox, oy) { float w = easuTapWeight(float2(ox, oy) - f, dir, stretch); acc += (col) * w; wsum += w; }
    ACC_TAP(b,  0.0, -1.0); ACC_TAP(c,  1.0, -1.0);
    ACC_TAP(e, -1.0,  0.0); ACC_TAP(f0, 0.0,  0.0); ACC_TAP(g, 1.0, 0.0); ACC_TAP(h, 2.0, 0.0);
    ACC_TAP(i, -1.0,  1.0); ACC_TAP(j,  0.0,  1.0); ACC_TAP(k, 1.0, 1.0); ACC_TAP(l, 2.0, 1.0);
    ACC_TAP(n,  0.0,  2.0); ACC_TAP(o,  1.0,  2.0);
    #undef ACC_TAP

    // Anti-ringing clamp strictly inside the 2x2 core footprint min/max.
    float3 mn = min(min(f0, g), min(j, k));
    float3 mx = max(max(f0, g), max(j, k));
    return clamp(acc / max(wsum, 1e-5), mn, mx);
}

float3 applyRcas(Texture2D<float4> tex, float2 uv, float3 center, float strength) {
    float3 outCol = center;
    [branch] if (strength > 0.001) {
        float2 stepUv = texel.xy * 0.85;
        float3 n = tex.SampleLevel(linearClamp, uv + float2( 0, -stepUv.y), 0).rgb;
        float3 s = tex.SampleLevel(linearClamp, uv + float2( 0,  stepUv.y), 0).rgb;
        float3 w = tex.SampleLevel(linearClamp, uv + float2(-stepUv.x,  0), 0).rgb;
        float3 e = tex.SampleLevel(linearClamp, uv + float2( stepUv.x,  0), 0).rgb;
        float3 mn = min(center, min(min(n, s), min(w, e)));
        float3 mx = max(center, max(max(n, s), max(w, e)));
        float contrast = max(lumaFast(mx) - lumaFast(mn), 0.0);
        // Attenuate sharpening on high-contrast silhouette edges and near-flat sky gradients to prevent halos/noise.
        float adapt = smoothstep(0.012, 0.06, contrast) * (1.0 - smoothstep(0.35, 0.85, contrast));
        float lobe = -0.18 * strength * adapt;
        float3 res = (center + lobe * (n + s + w + e)) / max(1.0 + 4.0 * lobe, 0.25);
        outCol = clamp(res, mn, mx);
    }
    return outCol;
}

float3 samplePresent(Texture2D<float4> tex, float2 uv) {
    float3 outCol = 0;
    [branch] if (grade0.z < 0.5) {
        outCol = tex.SampleLevel(linearClamp, uv, 0).rgb;
    } else {
        float3 c = (grade0.z < 1.5) ? sampleEasu(tex, uv) : tex.SampleLevel(linearClamp, uv, 0).rgb;
        outCol = applyRcas(tex, uv, c, grade0.w);
    }
    return outCol;
}

// ---------------------------------------------------------------- crossfade / present
float4 PS_Blend(VO i) : SV_Target {
    float3 a = samplePresent(src0, i.uv);
    float tRaw = saturate(frame.x);
    if (tRaw <= 0) return float4(a, 1);
    float3 b = samplePresent(src1, i.uv);
    if (tRaw >= 1) return float4(b, 1);
    int tid = (int)round(frame.y);
    bool mini = grade1.z > 0.5;
    // S-key style switch (tid < 0): always crisp smooth dissolve, never stepped on twos.
    if (tid < 0) return float4(lerp(a, b, smoothstep(0, 1, tRaw)), 1);

    float t = quantizeProgress(tRaw, mini);
    float seed = frame.z;
    float aspect = max(frame.w, 0.5);

    if (tid == 1) return float4(trWhiteout(i.uv, t, seed, aspect, mini), 1);
    if (tid == 2) return float4(trFrostWipe(i.uv, t, seed, aspect, mini), 1);
    if (tid == 3) return float4(trBokeh(i.uv, t, seed, aspect, mini), 1);
    if (tid == 4) return float4(trEmber(i.uv, t, seed, aspect, mini), 1);
    if (tid == 5) return float4(trSlideIn(i.uv, t, seed, aspect, mini), 1);
    if (tid == 6) return float4(trStarburst(i.uv, t, seed, aspect, mini), 1);
    if (tid == 7) return float4(trPageTurn(i.uv, t, seed, aspect, mini), 1);
    if (tid == 8) return float4(trRibbon(i.uv, t, seed, aspect, mini), 1);
    if (tid == 9) return float4(trSnowGlobe(i.uv, t, seed, aspect, mini), 1);
    if (tid == 10) return float4(trMatchCut(i.uv, t, seed, aspect, mini), 1);
    if (tid >= 11 && tid <= 16) return float4(trActorWipe(i.uv, t, seed, aspect, mini, tid), 1);

    return float4(lerp(a, b, smoothstep(0, 1, t)), 1);
}
