#include "mesh.hpp"
#include "gpu.hpp"

namespace wp {

uint8_t toSrgb8(float l) {
    l = sat(l); float s = l <= .0031308f ? l * 12.92f : 1.055f * std::pow(l, 1 / 2.4f) - .055f;
    return uint8_t(std::lround(s * 255.f));
}

static V3 normalXform(const M4& m, V3 n) {
    // Cofactor of the 3x3 part == inverse-transpose up to scale.
    V3 c0{m.m[0][0], m.m[1][0], m.m[2][0]}, c1{m.m[0][1], m.m[1][1], m.m[2][1]}, c2{m.m[0][2], m.m[1][2], m.m[2][2]};
    V3 a = cross(c1, c2), b = cross(c2, c0), c = cross(c0, c1);
    return normalize(a * n.x + b * n.y + c * n.z);
}

static uint8_t unorm8(float x) { return uint8_t(std::lround(sat(x) * 255.f)); }

void setWaterFlow(Vertex& v, V2 vel, float foam, float depth) {
    v.b[1] = 1;
    v.w[0] = unorm8((128 + 16 * vel.x) / 255); v.w[1] = unorm8((128 + 16 * vel.y) / 255);
    v.w[2] = unorm8(foam); v.w[3] = unorm8(depth / 4);
}

void setFallsCurtain(Vertex& v, float across, float drop, float aeration, float height) {
    v.b[1] = 2; v.b[2] = uint8_t(std::lround(std::fmin(std::fmax(height, 0.f), 255.f)));
    v.w[0] = unorm8(across * .5f + .5f); v.w[1] = unorm8(drop); v.w[2] = unorm8(aeration); v.w[3] = 0;
}

void setOceanWave(Vertex& v, float shoreDist, float floeFoam) {
    v.b[1] = 3;
    v.w[0] = unorm8(shoreDist / 25.f); v.w[1] = unorm8(floeFoam); v.w[2] = 0; v.w[3] = 0;
}

void setRockWet(Vertex& v, float wet) { v.w[1] = unorm8(wet); }

void setStrand(Vertex& v, V3 d) { v.b[1] = unorm8(d.x * .5f + .5f); v.b[2] = unorm8(d.y * .5f + .5f); v.b[3] = unorm8(d.z * .5f + .5f); }

void MeshData::signFace(const M4& m, float halfW, float halfH, uint8_t layer, bool skinned, int bone) {
    V3 n = normalXform(m, {0, 0, 1});
    const V3 pts[4] = {{-halfW, halfH, 0}, {halfW, halfH, 0}, {halfW, -halfH, 0}, {-halfW, -halfH, 0}};
    const uint8_t uv[4][2] = {{0, 0}, {255, 0}, {255, 255}, {0, 255}};
    uint32_t idx[4];
    for (int k = 0; k < 4; k++) {
        idx[k] = add(m.point(pts[k]), n, {{1, 1, 1}, M_SIGN}, bone);
        auto& vx = v[idx[k]];
        if (skinned) {
            vx.b[0] = uint8_t(bone); vx.b[1] = uv[k][0]; vx.b[2] = uv[k][1]; vx.b[3] = layer;
            vx.w[0] = 255; vx.w[1] = vx.w[2] = vx.w[3] = 0;
        } else {
            vx.w[0] = uv[k][0]; vx.w[1] = uv[k][1]; vx.w[2] = layer; vx.w[3] = 255;
        }
    }
    quad(idx[0], idx[1], idx[2], idx[3]);
}

uint32_t MeshData::add(V3 p, V3 n, Paint paint, int bone) {
    Vertex x{};
    x.p[0] = p.x; x.p[1] = p.y; x.p[2] = p.z; x.n[0] = n.x; x.n[1] = n.y; x.n[2] = n.z;
    x.c[0] = toSrgb8(paint.color.x); x.c[1] = toSrgb8(paint.color.y); x.c[2] = toSrgb8(paint.color.z); x.c[3] = paint.mat;
    x.b[0] = uint8_t(bone); x.w[0] = 255;
    v.push_back(x); return uint32_t(v.size() - 1);
}

void MeshData::append(const MeshData& o, const M4& m) {
    uint32_t base = uint32_t(v.size());
    for (auto x : o.v) {
        V3 p = m.point({x.p[0], x.p[1], x.p[2]}), n = normalXform(m, {x.n[0], x.n[1], x.n[2]});
        x.p[0] = p.x; x.p[1] = p.y; x.p[2] = p.z; x.n[0] = n.x; x.n[1] = n.y; x.n[2] = n.z; v.push_back(x);
    }
    for (auto k : o.i) i.push_back(base + k);
}

void MeshData::sphere(const M4& m, Paint p, int seg, int rings) {
    uint32_t base = uint32_t(v.size());
    for (int r = 0; r <= rings; r++) {
        float th = PI * r / rings;
        for (int s = 0; s <= seg; s++) {
            float ph = TAU * s / seg; V3 d{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
            add(m.point(d), normalXform(m, d), p);
        }
    }
    for (int r = 0; r < rings; r++) for (int s = 0; s < seg; s++) {
        uint32_t a = base + r * (seg + 1) + s, b = a + seg + 1;
        // Rows touching a pole: one of the quad's two triangles has zero area (two corners at the pole); skip it.
        if (rings >= 2 && r == 0) tri(a, b + 1, b);
        else if (rings >= 2 && r == rings - 1) tri(a, a + 1, b + 1);
        else quad(a, a + 1, b + 1, b);
    }
}

void MeshData::roundBox(const M4& m, V3 half, float rad, Paint p, int seg) {
    // Cube-sphere: each face is a grid, projected to a rounded box.
    rad = std::min(rad, std::min(half.x, std::min(half.y, half.z)));
    V3 inner = half - V3{rad, rad, rad};
    int n = seg * 2 + 2;
    const V3 axes[6][3] = {{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
                           {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}, {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}};
    for (auto& f : axes) {
        uint32_t base = uint32_t(v.size());
        for (int a = 0; a <= n; a++) for (int b = 0; b <= n; b++) {
            float u = a / float(n) * 2 - 1, w = b / float(n) * 2 - 1;
            V3 q = f[0] + f[1] * u + f[2] * w;
            V3 c{clamp(q.x, -1, 1) * inner.x, clamp(q.y, -1, 1) * inner.y, clamp(q.z, -1, 1) * inner.z};
            // Direction from the inner box to the surface point.
            V3 s{q.x * half.x, q.y * half.y, q.z * half.z};
            V3 d = s - c; float l = length(d); V3 nn = l > 1e-6f ? d / l : f[0];
            add(m.point(c + nn * rad), normalXform(m, nn), p);
        }
        for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) {
            uint32_t i0 = base + a * (n + 1) + b; quad(i0, i0 + n + 1, i0 + n + 2, i0 + 1);
        }
    }
}

void MeshData::box(const M4& m, V3 h, Paint p) {
    const V3 N[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (auto n : N) {
        V3 u = std::fabs(n.y) > .5f ? V3{1, 0, 0} : V3{0, 1, 0}; V3 w = cross(n, u);
        uint32_t base = uint32_t(v.size());
        for (int k = 0; k < 4; k++) {
            float su = (k == 0 || k == 3) ? -1.f : 1.f, sw = (k < 2) ? -1.f : 1.f;
            V3 q = n + u * su + w * sw; add(m.point(q * h), normalXform(m, n), p);
        }
        quad(base, base + 1, base + 2, base + 3);
    }
}

void MeshData::cylinder(const M4& m, float r0, float r1, float h, Paint p, int seg, bool caps) {
    uint32_t base = uint32_t(v.size()); float slope = (r0 - r1) / h;
    for (int k = 0; k <= 1; k++) for (int s = 0; s <= seg; s++) {
        float a = TAU * s / seg, r = k ? r1 : r0; V3 d{std::cos(a), 0, std::sin(a)};
        add(m.point({d.x * r, k * h, d.z * r}), normalXform(m, normalize({d.x, slope, d.z})), p);
    }
    for (int s = 0; s < seg; s++) quad(base + s, base + seg + 1 + s, base + seg + 2 + s, base + s + 1);
    if (!caps) return;
    for (int k = 0; k <= 1; k++) {
        float r = k ? r1 : r0; if (r < .001f) continue;
        V3 n{0, k ? 1.f : -1.f, 0}; uint32_t c = add(m.point({0, k * h, 0}), normalXform(m, n), p);
        for (int s = 0; s <= seg; s++) { float a = TAU * s / seg; add(m.point({std::cos(a) * r, k * h, std::sin(a) * r}), normalXform(m, n), p); }
        for (int s = 0; s < seg; s++) { if (k) tri(c, c + 2 + s, c + 1 + s); else tri(c, c + 1 + s, c + 2 + s); }
    }
}

void MeshData::torus(const M4& m, float R, float r, Paint p, int seg, int side) {
    uint32_t base = uint32_t(v.size());
    for (int s = 0; s <= seg; s++) for (int t = 0; t <= side; t++) {
        float a = TAU * s / seg, b = TAU * t / side; V3 c{std::cos(a) * R, 0, std::sin(a) * R};
        V3 n{std::cos(a) * std::cos(b), std::sin(b), std::sin(a) * std::cos(b)};
        add(m.point(c + n * r), normalXform(m, n), p);
    }
    for (int s = 0; s < seg; s++) for (int t = 0; t < side; t++) {
        uint32_t a = base + s * (side + 1) + t, b = a + side + 1; quad(a, b, b + 1, a + 1);
    }
}

void MeshData::lathe(const M4& m, const std::vector<V2>& prof, Paint p, int seg, bool smoothN) {
    int np = int(prof.size()); if (np < 2) return;
    std::vector<V2> nrm(np);
    for (int k = 0; k < np; k++) {
        V2 a = prof[std::max(0, k - 1)], b = prof[std::min(np - 1, k + 1)];
        float dr = b.x - a.x, dy = b.y - a.y; float l = std::sqrt(dr * dr + dy * dy) + 1e-9f; nrm[k] = {dy / l, -dr / l};
    }
    if (!smoothN) {
        // Flat-ish rings: duplicate per segment for crisp silhouettes.
        for (int k = 0; k + 1 < np; k++) {
            float dr = prof[k + 1].x - prof[k].x, dy = prof[k + 1].y - prof[k].y; float l = std::sqrt(dr * dr + dy * dy) + 1e-9f;
            V2 n{dy / l, -dr / l}; uint32_t base = uint32_t(v.size());
            for (int j = 0; j < 2; j++) for (int s = 0; s <= seg; s++) {
                float a = TAU * s / seg; V3 d{std::cos(a), 0, std::sin(a)}; V2 q = prof[k + j];
                add(m.point({d.x * q.x, q.y, d.z * q.x}), normalXform(m, normalize({d.x * n.x, n.y, d.z * n.x})), p);
            }
            for (int s = 0; s < seg; s++) quad(base + s, base + seg + 1 + s, base + seg + 2 + s, base + s + 1);
        }
        return;
    }
    uint32_t base = uint32_t(v.size());
    for (int k = 0; k < np; k++) for (int s = 0; s <= seg; s++) {
        float a = TAU * s / seg; V3 d{std::cos(a), 0, std::sin(a)};
        add(m.point({d.x * prof[k].x, prof[k].y, d.z * prof[k].x}), normalXform(m, normalize({d.x * nrm[k].x, nrm[k].y, d.z * nrm[k].x})), p);
    }
    for (int k = 0; k + 1 < np; k++) for (int s = 0; s < seg; s++) {
        uint32_t a = base + k * (seg + 1) + s, b = a + seg + 1; quad(a, b, b + 1, a + 1);
    }
}

void MeshData::tube(const std::vector<V3>& pts, const std::vector<float>& rad, Paint p, int side) {
    int n = int(pts.size()); if (n < 2) return;
    uint32_t base = uint32_t(v.size());
    V3 prevSide = std::fabs(normalize(pts[1] - pts[0]).y) < .9f ? V3{0, 1, 0} : V3{1, 0, 0};
    for (int k = 0; k < n; k++) {
        V3 t = normalize(pts[std::min(n - 1, k + 1)] - pts[std::max(0, k - 1)]);
        V3 s = normalize(cross(t, prevSide)); V3 u = cross(s, t); prevSide = u;
        float r = rad[std::min(k, int(rad.size()) - 1)];
        for (int j = 0; j <= side; j++) {
            float a = TAU * j / side; V3 d = s * std::cos(a) + u * std::sin(a); add(pts[k] + d * r, d, p);
        }
    }
    for (int k = 0; k + 1 < n; k++) for (int j = 0; j < side; j++) {
        uint32_t a = base + k * (side + 1) + j, b = a + side + 1; quad(a, a + 1, b + 1, b);
    }
}

void MeshData::grid(float x0, float z0, float x1, float z1, int nx, int nz, const std::function<float(float, float)>& h,
                    const std::function<Paint(float, float, float, V3)>& paint) {
    uint32_t base = uint32_t(v.size());
    float dx = (x1 - x0) / nx, dz = (z1 - z0) / nz;
    for (int j = 0; j <= nz; j++) for (int k = 0; k <= nx; k++) {
        float x = x0 + k * dx, z = z0 + j * dz, y = h(x, z);
        float e = std::max(dx, dz) * .5f;
        V3 n = normalize({h(x - e, z) - h(x + e, z), 2 * e, h(x, z - e) - h(x, z + e)});
        add({x, y, z}, n, paint(x, y, z, n));
    }
    for (int j = 0; j < nz; j++) for (int k = 0; k < nx; k++) {
        uint32_t a = base + j * (nx + 1) + k, b = a + nx + 1; quad(a, b, b + 1, a + 1);
    }
}

void MeshData::computeBounds() {
    lo = {1e9f, 1e9f, 1e9f}; hi = {-1e9f, -1e9f, -1e9f};
    for (auto& x : v) {
        lo = {std::min(lo.x, x.p[0]), std::min(lo.y, x.p[1]), std::min(lo.z, x.p[2])};
        hi = {std::max(hi.x, x.p[0]), std::max(hi.y, x.p[1]), std::max(hi.z, x.p[2])};
    }
}

#ifdef _WIN32
void GpuMesh::upload(Gpu& gpu, const MeshData& d) {
    release();
    if (d.v.empty() || d.i.empty()) return;
    vb = gpu.buffer(UINT(d.v.size() * sizeof(Vertex)), D3D11_BIND_VERTEX_BUFFER, d.v.data()).Detach();
    ib = gpu.buffer(UINT(d.i.size() * 4), D3D11_BIND_INDEX_BUFFER, d.i.data()).Detach();
    count = uint32_t(d.i.size());
    MeshData tmp; tmp.v = d.v; tmp.computeBounds(); lo = tmp.lo; hi = tmp.hi;
    cutout = std::any_of(d.v.begin(), d.v.end(), [](const Vertex& x) { return x.c[3] == M_PHOTOTREE; });
    reflective = std::any_of(d.v.begin(), d.v.end(), [](const Vertex& x) { return x.c[3] == M_ICE || x.c[3] == M_WATER; });
    reflectiveHigh = std::any_of(d.v.begin(), d.v.end(), [](const Vertex& x) { return x.c[3] == M_FLOORWOOD || x.c[3] == M_PAVING; });
    lampCount = 0;
    for (size_t t = 0; t + 2 < d.i.size(); t += 3) { uint8_t m = d.v[d.i[t]].c[3]; if (m == M_LAMP || m == M_BLINKLAMP) lampCount += 3; }
}

void GpuMesh::release() {
    if (vb) vb->Release(); if (ib) ib->Release(); vb = ib = nullptr; count = 0;
}
#endif

} // namespace wp
