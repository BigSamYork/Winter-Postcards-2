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
    const int N = 40;
    [loop] for (int k = 1; k < N; k++) {
        float r = sqrt((k + .5) / N); float a = k * 2.39996;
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

// ---------------------------------------------------------------- crossfade / present
float4 PS_Blend(VO i) : SV_Target {
    float3 a = src0.SampleLevel(linearClamp, i.uv, 0).rgb;
    float tRaw = saturate(frame.x);
    if (tRaw <= 0) return float4(a, 1);
    float3 b = src1.SampleLevel(linearClamp, i.uv, 0).rgb;
    if (tRaw >= 1) return float4(b, 1);
    int tid = (int)round(frame.y);
    bool mini = grade1.z > 0.5;
    // S-key style switch (tid < 0): always crisp smooth dissolve, never stepped on twos.
    if (tid < 0) return float4(lerp(a, b, smoothstep(0, 1, tRaw)), 1);
    float t = mini ? saturate(floor(tRaw * 38.4 + 0.5) / 38.4) : tRaw;
    return float4(lerp(a, b, smoothstep(0, 1, t)), 1);
}
