#include "sdf.hpp"
#include "../core/random.hpp"
#include <unordered_map>
#include <cfloat>

namespace wp {

SdfPrim& SdfModel::capsule(V3 a, V3 b, float ra, float rb, int bone, Paint p, float blend, int bone2) {
    SdfPrim s; s.kind = SdfPrim::Capsule; s.a = a; s.b = b; s.ra = ra; s.rb = rb; s.bone = bone; s.bone2 = bone2; s.paint = p; s.blend = blend;
    prims.push_back(s); return prims.back();
}
SdfPrim& SdfModel::cone(V3 a, V3 b, float ra, float rb, int bone, Paint p, float blend, int bone2, float round) {
    SdfPrim s; s.kind = SdfPrim::Cone; s.a = a; s.b = b; s.ra = ra; s.rb = rb; s.radii = {round, 0, 0}; s.bone = bone; s.bone2 = bone2; s.paint = p; s.blend = blend;
    prims.push_back(s); return prims.back();
}
SdfPrim& SdfModel::ellipsoid(V3 c, V3 r, int bone, Paint p, float blend, Q rot) {
    SdfPrim s; s.kind = SdfPrim::Ellipsoid; s.a = c; s.radii = r; s.rot = rot; s.bone = bone; s.paint = p; s.blend = blend;
    prims.push_back(s); return prims.back();
}
SdfPrim& SdfModel::box(V3 c, V3 half, float round, int bone, Paint p, float blend, Q rot) {
    SdfPrim s; s.kind = SdfPrim::RoundBox; s.a = c; s.radii = half; s.ra = round; s.rot = rot; s.bone = bone; s.paint = p; s.blend = blend;
    prims.push_back(s); return prims.back();
}
SdfPrim& SdfModel::torus(V3 c, float R, float r, int bone, Paint p, float blend, Q rot) {
    SdfPrim s; s.kind = SdfPrim::Torus; s.a = c; s.radii = {R, r, 0}; s.rot = rot; s.bone = bone; s.paint = p; s.blend = blend;
    prims.push_back(s); return prims.back();
}
SdfPrim& SdfModel::column(V3 c, V3 r, float length, float taper, int bone, Paint p, float blend, Q rot) {
    SdfPrim s; s.kind = SdfPrim::Column; s.a = c; s.radii = r; s.ra = length; s.rb = taper; s.rot = rot; s.bone = bone; s.paint = p; s.blend = blend;
    prims.push_back(s); return prims.back();
}

namespace {
float noise3(V3 p) {
    float ix = std::floor(p.x), iy = std::floor(p.y), iz = std::floor(p.z);
    float fx = smoother(p.x - ix), fy = smoother(p.y - iy), fz = smoother(p.z - iz);
    auto h = [&](int dx, int dy, int dz) {
        return hash01(hashCombine(hashCombine(uint32_t(int(ix) + dx), uint32_t(int(iy) + dy)), uint32_t(int(iz) + dz)));
    };
    float a = mix(mix(h(0, 0, 0), h(1, 0, 0), fx), mix(h(0, 1, 0), h(1, 1, 0), fx), fy);
    float b = mix(mix(h(0, 0, 1), h(1, 0, 1), fx), mix(h(0, 1, 1), h(1, 1, 1), fx), fy);
    return mix(a, b, fz) * 2 - 1;
}

// Round cone (iq). Returns distance and the parameter t along a->b.
float roundCone(V3 p, V3 a, V3 b, float r1, float r2, float& tOut) {
    V3 ba = b - a; float l2 = dot(ba, ba);
    if (l2 < 1e-10f) { tOut = 0; return length(p - a) - r1; }
    float rr = r1 - r2, a2 = l2 - rr * rr, il2 = 1.f / l2;
    V3 pa = p - a; float y = dot(pa, ba), z = y - l2;
    V3 xv = pa * l2 - ba * y; float x2 = dot(xv, xv), y2 = y * y * l2, z2 = z * z * l2;
    float k = (rr < 0 ? -1.f : 1.f) * rr * rr * x2;
    tOut = clamp(y * il2, 0, 1);
    if ((z < 0 ? -1.f : 1.f) * a2 * z2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if ((y < 0 ? -1.f : 1.f) * a2 * y2 < k) return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

// Flat-capped truncated cone / frustum (iq): clean flat circular top & bottom caps at a and b (zero protruding hemispheres!).
float cappedCone(V3 p, V3 a, V3 b, float ra, float rb, float round, float& tOut) {
    float r = std::max(0.f, round);
    float r1 = std::max(.002f, ra - r), r2 = std::max(.002f, rb - r);
    V3 ba = b - a;
    float baba = dot(ba, ba);
    if (baba < 1e-10f) { tOut = 0; return length(p - a) - std::max(ra, rb); }
    V3 pa = p - a;
    float papa = dot(pa, pa);
    float paba = dot(pa, ba) / baba;
    tOut = clamp(paba, 0.f, 1.f);
    float x = std::sqrt(std::max(0.f, papa - paba * paba * baba));
    float cax = std::max(0.f, x - (paba < .5f ? r1 : r2));
    float cay = std::fabs(paba - .5f) - .5f;
    float rba = r2 - r1;
    float k = rba * rba + baba;
    float f = clamp((rba * (x - r1) + paba * baba) / k, 0.f, 1.f);
    float cbx = x - r1 - f * rba;
    float cby = paba - f;
    float s = (cbx < 0.f && cay < 0.f) ? -1.f : 1.f;
    return s * std::sqrt(std::min(cax * cax + cay * cay * baba, cbx * cbx + cby * cby * baba)) - r;
}

float primDist(const SdfPrim& s, V3 p, float& t) {
    t = 0; float d;
    switch (s.kind) {
    case SdfPrim::Capsule: d = roundCone(p, s.a, s.b, s.ra, s.rb, t); break;
    case SdfPrim::Cone: d = cappedCone(p, s.a, s.b, s.ra, s.rb, s.radii.x, t); break;
    case SdfPrim::Ellipsoid: {
        V3 q = s.rot.conj().rotate(p - s.a); V3 r = s.radii;
        float k0 = length({q.x / r.x, q.y / r.y, q.z / r.z}), k1 = length({q.x / (r.x * r.x), q.y / (r.y * r.y), q.z / (r.z * r.z)});
        d = k1 > 1e-9f ? k0 * (k0 - 1) / k1 : -std::min(r.x, std::min(r.y, r.z));
        break;
    }
    case SdfPrim::RoundBox: {
        V3 q = s.rot.conj().rotate(p - s.a); V3 h = s.radii - V3{s.ra, s.ra, s.ra};
        V3 e{std::fabs(q.x) - h.x, std::fabs(q.y) - h.y, std::fabs(q.z) - h.z};
        V3 m{std::max(e.x, 0.f), std::max(e.y, 0.f), std::max(e.z, 0.f)};
        d = length(m) + std::min(std::max(e.x, std::max(e.y, e.z)), 0.f) - s.ra;
        break;
    }
    case SdfPrim::Torus: {
        V3 q = s.rot.conj().rotate(p - s.a); float a = std::sqrt(q.x * q.x + q.z * q.z) - s.radii.x;
        d = std::sqrt(a * a + q.y * q.y) - s.radii.y; break;
    }
    case SdfPrim::Column: {   // ellipsoid distance with the lower half's straight run removed (approximate under taper)
        V3 q = s.rot.conj().rotate(p - s.a); V3 r = s.radii;
        float ext = clamp(-q.y, 0.f, s.ra), sc = 1 - s.rb * (s.ra > 0 ? (ext / s.ra) * (ext / s.ra) : 0.f);
        q.y += ext; q.x /= sc; q.z /= sc;
        float k0 = length({q.x / r.x, q.y / r.y, q.z / r.z}), k1 = length({q.x / (r.x * r.x), q.y / (r.y * r.y), q.z / (r.z * r.z)});
        d = (k1 > 1e-9f ? k0 * (k0 - 1) / k1 : -std::min(r.x, std::min(r.y, r.z))) * sc;
        break;
    }
    default: {
        d = 1e3f;
    }
    }
    if (s.noiseAmp > 0) d += s.noiseAmp * noise3(p * 38.f);
    return d;
}

void primBounds(const SdfPrim& s, V3& lo, V3& hi) {
    float m = s.blend + s.noiseAmp + .01f;
    if (s.kind == SdfPrim::Capsule || s.kind == SdfPrim::Cone) {
        float r = std::max(s.ra, s.rb) + m;
        lo = {std::min(s.a.x, s.b.x) - r, std::min(s.a.y, s.b.y) - r, std::min(s.a.z, s.b.z) - r};
        hi = {std::max(s.a.x, s.b.x) + r, std::max(s.a.y, s.b.y) + r, std::max(s.a.z, s.b.z) + r};
        return;
    }
    if (s.kind == SdfPrim::Column && s.rot.x == 0 && s.rot.y == 0 && s.rot.z == 0) {   // upright: tight bounds
        V3 r = s.radii + V3{m, m, m};
        lo = s.a - V3{r.x, r.y + s.ra, r.z}; hi = s.a + r;
        return;
    }
    float r = s.kind == SdfPrim::Torus ? s.radii.x + s.radii.y : length(s.radii) + s.ra;   // column: ra is its straight run
    r += m; lo = s.a - V3{r, r, r}; hi = s.a + V3{r, r, r};
}

inline float smin(float a, float b, float k) { if (k <= 0) return std::min(a, b); float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::min(a, b) - h * h * k * .25f; }
inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }

struct Field {
    const SdfModel& m; std::vector<V3> lo, hi;
    explicit Field(const SdfModel& mm) : m(mm) {
        for (auto& p : m.prims) { V3 a, b; primBounds(p, a, b); lo.push_back(a); hi.push_back(b); }
    }
    float eval(V3 p) const {
        float d = 1e3f, t;
        for (size_t i = 0; i < m.prims.size(); i++) {
            const auto& s = m.prims[i]; if (s.paintOnly) continue;
            if (p.x < lo[i].x || p.y < lo[i].y || p.z < lo[i].z || p.x > hi[i].x || p.y > hi[i].y || p.z > hi[i].z) continue;
            float e = primDist(s, p, t);
            d = s.subtract ? smax(d, -e, s.blend) : smin(d, e, s.blend);
        }
        return d;
    }
};
} // namespace

thread_local float gSdfCellScale = 1.f;

MeshData polygonize(const SdfModel& m) {
    Field field(m);
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (size_t i = 0; i < m.prims.size(); i++) {
        if (m.prims[i].subtract || m.prims[i].paintOnly) continue;
        lo = {std::min(lo.x, field.lo[i].x), std::min(lo.y, field.lo[i].y), std::min(lo.z, field.lo[i].z)};
        hi = {std::max(hi.x, field.hi[i].x), std::max(hi.y, field.hi[i].y), std::max(hi.z, field.hi[i].z)};
    }
    const float h = m.cell * gSdfCellScale;
    lo -= V3{h * 2, h * 2, h * 2}; hi += V3{h * 2, h * 2, h * 2};
    int nx = int(std::ceil((hi.x - lo.x) / h)) + 1, ny = int(std::ceil((hi.y - lo.y) / h)) + 1, nz = int(std::ceil((hi.z - lo.z) / h)) + 1;
    auto idx = [&](int x, int y, int z) { return (size_t(z) * ny + y) * nx + x; };
    std::vector<float> val(size_t(nx) * ny * nz, 1e3f);
    // Accumulate primitives over their own bounds only.
    for (size_t i = 0; i < m.prims.size(); i++) {
        const auto& s = m.prims[i]; if (s.paintOnly) continue;
        int x0 = std::max(0, int((field.lo[i].x - lo.x) / h)), x1 = std::min(nx - 1, int((field.hi[i].x - lo.x) / h) + 1);
        int y0 = std::max(0, int((field.lo[i].y - lo.y) / h)), y1 = std::min(ny - 1, int((field.hi[i].y - lo.y) / h) + 1);
        int z0 = std::max(0, int((field.lo[i].z - lo.z) / h)), z1 = std::min(nz - 1, int((field.hi[i].z - lo.z) / h) + 1);
        float t;
        for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            V3 p = lo + V3{x * h, y * h, z * h}; float e = primDist(s, p, t); float& d = val[idx(x, y, z)];
            d = s.subtract ? smax(d, -e, s.blend) : smin(d, e, s.blend);
        }
    }
    // Surface nets: one vertex per sign-changing cell.
    std::vector<int32_t> cellVert(size_t(nx) * ny * nz, -1);
    MeshData out;
    std::vector<V3> pos;
    static const int E[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (int z = 0; z + 1 < nz; z++) for (int y = 0; y + 1 < ny; y++) for (int x = 0; x + 1 < nx; x++) {
        float c[8]; int mask = 0;
        for (int k = 0; k < 8; k++) { c[k] = val[idx(x + (k & 1), y + ((k >> 1) & 1), z + ((k >> 2) & 1))]; if (c[k] < 0) mask |= 1 << k; }
        if (mask == 0 || mask == 255) continue;
        V3 sum{}; int n = 0;
        for (auto& e : E) {
            float a = c[e[0]], b = c[e[1]]; if ((a < 0) == (b < 0)) continue;
            float t = a / (a - b);
            V3 pa{float(e[0] & 1), float((e[0] >> 1) & 1), float((e[0] >> 2) & 1)}, pb{float(e[1] & 1), float((e[1] >> 1) & 1), float((e[1] >> 2) & 1)};
            sum += mix(pa, pb, t); n++;
        }
        V3 p = lo + (V3{float(x), float(y), float(z)} + sum / float(n)) * h;
        cellVert[idx(x, y, z)] = int32_t(pos.size()); pos.push_back(p);
    }
    // Project vertices onto the true surface (two Newton steps) for smoothness.
    for (auto& p : pos) {
        for (int it = 0; it < 2; it++) {
            float e = h * .25f, d = field.eval(p);
            V3 g{field.eval(p + V3{e, 0, 0}) - field.eval(p - V3{e, 0, 0}), field.eval(p + V3{0, e, 0}) - field.eval(p - V3{0, e, 0}), field.eval(p + V3{0, 0, e}) - field.eval(p - V3{0, 0, e})};
            float gl = length(g) / (2 * e); if (gl < 1e-4f) break;
            V3 nrm = normalize(g); float step = clamp(d / gl, -h * .5f, h * .5f); p -= nrm * step;
        }
    }
    // Quads across sign-changing grid edges.
    std::vector<uint32_t> tris;
    for (int z = 1; z + 1 < nz; z++) for (int y = 1; y + 1 < ny; y++) for (int x = 1; x + 1 < nx; x++) {
        float v0 = val[idx(x, y, z)];
        for (int axis = 0; axis < 3; axis++) {
            int dx = axis == 0, dy = axis == 1, dz = axis == 2;
            float v1 = val[idx(x + dx, y + dy, z + dz)];
            if ((v0 < 0) == (v1 < 0)) continue;
            // The 4 cells around this edge.
            int c[4];
            if (axis == 0) { c[0] = cellVert[idx(x, y - 1, z - 1)]; c[1] = cellVert[idx(x, y, z - 1)]; c[2] = cellVert[idx(x, y, z)]; c[3] = cellVert[idx(x, y - 1, z)]; }
            else if (axis == 1) { c[0] = cellVert[idx(x - 1, y, z - 1)]; c[1] = cellVert[idx(x - 1, y, z)]; c[2] = cellVert[idx(x, y, z)]; c[3] = cellVert[idx(x, y, z - 1)]; }
            else { c[0] = cellVert[idx(x - 1, y - 1, z)]; c[1] = cellVert[idx(x, y - 1, z)]; c[2] = cellVert[idx(x, y, z)]; c[3] = cellVert[idx(x - 1, y, z)]; }
            if (c[0] < 0 || c[1] < 0 || c[2] < 0 || c[3] < 0) continue;
            bool flip = v0 < 0; if (axis == 1) flip = !flip;
            if (flip) { tris.insert(tris.end(), {uint32_t(c[0]), uint32_t(c[1]), uint32_t(c[2]), uint32_t(c[0]), uint32_t(c[2]), uint32_t(c[3])}); }
            else { tris.insert(tris.end(), {uint32_t(c[0]), uint32_t(c[2]), uint32_t(c[1]), uint32_t(c[0]), uint32_t(c[3]), uint32_t(c[2])}); }
        }
    }
    // Vertex attributes: normal, paint, skin weights.
    out.v.reserve(pos.size());
    for (auto& p : pos) {
        float e = h * .5f;
        V3 g{field.eval(p + V3{e, 0, 0}) - field.eval(p - V3{e, 0, 0}), field.eval(p + V3{0, e, 0}) - field.eval(p - V3{0, e, 0}), field.eval(p + V3{0, 0, e}) - field.eval(p - V3{0, 0, e})};
        V3 n = normalize(g);
        float best = FLT_MAX; Paint paint{}; int exclusiveBone = -1;
        // Prims before the last subtractor that contains this vertex were carved away here.
        int carvedBefore = -1;
        for (size_t i = 0; i < m.prims.size(); i++) {
            const auto& s = m.prims[i]; if (!s.subtract) continue;
            float t; if (primDist(s, p, t) < -h * .6f) carvedBefore = int(i);
        }
        float wsum[32] = {};
        float fallbackBest = FLT_MAX; Paint fallback{};
        for (size_t i = 0; i < m.prims.size(); i++) {
            const auto& s = m.prims[i]; if (s.subtract) continue;
            if (p.x < field.lo[i].x - .08f || p.y < field.lo[i].y - .08f || p.z < field.lo[i].z - .08f || p.x > field.hi[i].x + .08f || p.y > field.hi[i].y + .08f || p.z > field.hi[i].z + .08f) continue;
            float t, d = primDist(s, p, t);
            float score = (s.paintOnly ? d : std::fabs(d)) - s.priority;
            if (!s.paintOnly && int(i) < carvedBefore) { if (score < fallbackBest) { fallbackBest = score; fallback = s.paint; } continue; }
            if (s.paintOnly) { if (d <= 0 && score < best + .004f) { best = std::min(best, score); paint = s.paint; } continue; }
            if (score < best) { best = score; paint = s.paint; exclusiveBone = s.exclusive ? s.bone : -1; }
            float w = std::exp(-std::max(d, 0.f) * m.weightSharpness);
            if (s.bone2 >= 0) { float f = smooth((t - .55f) / .45f); wsum[s.bone] += w * (1 - f); wsum[s.bone2] += w * f; }
            else wsum[s.bone] += w;
        }
        if (best == FLT_MAX) paint = fallback;
        if (exclusiveBone >= 0) { for (auto& w : wsum) w = 0; wsum[exclusiveBone] = 1; }
        if (m.painter) paint = m.painter(p, n, paint);
        uint32_t vi = out.add(p, n, paint, 0);
        // Top-4 weights.
        int bi[4] = {0, 0, 0, 0}; float bw[4] = {0, 0, 0, 0};
        for (int b = 0; b < 32; b++) {
            float w = wsum[b]; if (w <= 0) continue;
            for (int k = 0; k < 4; k++) if (w > bw[k]) { for (int j = 3; j > k; j--) { bw[j] = bw[j - 1]; bi[j] = bi[j - 1]; } bw[k] = w; bi[k] = b; break; }
        }
        float tot = bw[0] + bw[1] + bw[2] + bw[3]; if (tot <= 0) { bw[0] = 1; tot = 1; }
        int acc = 0; auto& vx = out.v[vi];
        for (int k = 0; k < 4; k++) { vx.b[k] = uint8_t(bi[k]); int q = k < 3 ? int(std::lround(bw[k] / tot * 255)) : 255 - acc; q = std::max(0, std::min(255 - acc, q)); vx.w[k] = uint8_t(q); acc += q; }
    }
    out.i = std::move(tris);
    out.computeBounds();
    return out;
}

void appendRigid(MeshData& dst, const MeshData& part, int bone) {
    uint32_t base = uint32_t(dst.v.size());
    for (auto v : part.v) { v.b[0] = uint8_t(bone); v.b[1] = v.b[2] = v.b[3] = 0; v.w[0] = 255; v.w[1] = v.w[2] = v.w[3] = 0; dst.v.push_back(v); }
    for (auto i : part.i) dst.i.push_back(base + i);
}

float sdfEval(const SdfModel& m, V3 p) {
    float d = 1e3f, t;
    for (auto& s : m.prims) {
        if (s.paintOnly) continue;
        float e = primDist(s, p, t);
        d = s.subtract ? smax(d, -e, s.blend) : smin(d, e, s.blend);
    }
    return d;
}

V3 sdfProject(const SdfModel& m, V3 p, float offset, V3* nOut) {
    V3 n{0, 0, 1};
    for (int it = 0; it < 8; it++) {
        const float e = .0004f;
        V3 g{sdfEval(m, p + V3{e, 0, 0}) - sdfEval(m, p - V3{e, 0, 0}), sdfEval(m, p + V3{0, e, 0}) - sdfEval(m, p - V3{0, e, 0}),
             sdfEval(m, p + V3{0, 0, e}) - sdfEval(m, p - V3{0, 0, e})};
        if (length(g) < 1e-9f) break;
        n = normalize(g); p -= n * sdfEval(m, p);
    }
    if (nOut) *nOut = n;
    return p + n * offset;
}

} // namespace wp
