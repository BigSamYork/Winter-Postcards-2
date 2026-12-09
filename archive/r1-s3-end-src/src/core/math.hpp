#pragma once
// Minimal, dependency-free 3D math. Right-handed, y up; the show camera sits at
// the origin looking down -z (same convention as the original player).
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace wp {

constexpr float PI = 3.14159265358979f;
constexpr float TAU = 6.28318530717959f;

struct V2 { float x = 0, y = 0; };
struct V3 {
    float x = 0, y = 0, z = 0;
    constexpr V3() = default;
    constexpr V3(float a, float b, float c) : x(a), y(b), z(c) {}
    V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    V3 operator*(V3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    V3 operator/(float s) const { return {x / s, y / s, z / s}; }
    V3 operator-() const { return {-x, -y, -z}; }
    V3& operator+=(V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator-=(V3 o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    V3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
inline V3 operator*(float s, V3 v) { return v * s; }
struct V4 { float x = 0, y = 0, z = 0, w = 0; };

inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 normalize(V3 a) { float l = length(a); return l > 1e-12f ? a / l : V3{0, 1, 0}; }
inline float clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float sat(float v) { return clamp(v, 0.f, 1.f); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float smooth(float t) { t = sat(t); return t * t * (3 - 2 * t); }
inline float smoother(float t) { t = sat(t); return t * t * t * (t * (t * 6 - 15) + 10); }
inline float smoothstep(float a, float b, float x) { return smooth((x - a) / (b - a)); }
inline float ease(float t) { return smooth(t); }
// Rises 0->1 over [a,b], holds, falls 1->0 over [c,d].
inline float window(float x, float a, float b, float c, float d) { return smoothstep(a, b, x) * (1 - smoothstep(c, d, x)); }
inline float fract(float x) { return x - std::floor(x); }
inline float wrapAngle(float a) { a = std::fmod(a + PI, TAU); if (a < 0) a += TAU; return a - PI; }
inline float deg(float d) { return d * (PI / 180.f); }
inline V3 flat(V3 v) { return {v.x, 0, v.z}; }
inline float dist2D(V3 a, V3 b) { float dx = a.x - b.x, dz = a.z - b.z; return std::sqrt(dx * dx + dz * dz); }

// ---------------------------------------------------------------- quaternion
struct Q {
    float x = 0, y = 0, z = 0, w = 1;
    static Q axis(V3 a, float ang) { a = normalize(a); float s = std::sin(ang * .5f); return {a.x * s, a.y * s, a.z * s, std::cos(ang * .5f)}; }
    static Q rx(float a) { return {std::sin(a * .5f), 0, 0, std::cos(a * .5f)}; }
    static Q ry(float a) { return {0, std::sin(a * .5f), 0, std::cos(a * .5f)}; }
    static Q rz(float a) { return {0, 0, std::sin(a * .5f), std::cos(a * .5f)}; }
    // Intrinsic yaw (y), then pitch (x), then roll (z).
    static Q ypr(float yaw, float pitch, float roll) { return ry(yaw) * rx(pitch) * rz(roll); }
    Q operator*(Q b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    V3 rotate(V3 v) const {
        V3 u{x, y, z}; V3 t = cross(u, v) * 2.f; return v + t * w + cross(u, t);
    }
    Q conj() const { return {-x, -y, -z, w}; }
};
inline Q nlerp(Q a, Q b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; float s = d < 0 ? -1.f : 1.f;
    Q r{mix(a.x, b.x * s, t), mix(a.y, b.y * s, t), mix(a.z, b.z * s, t), mix(a.w, b.w * s, t)};
    float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w); return {r.x / l, r.y / l, r.z / l, r.w / l};
}
// Shortest rotation taking unit vector a onto unit vector b.
inline Q fromTo(V3 a, V3 b) {
    a = normalize(a); b = normalize(b); float d = dot(a, b);
    if (d < -0.99999f) { V3 ax = std::fabs(a.x) < .9f ? cross(a, {1, 0, 0}) : cross(a, {0, 1, 0}); return Q::axis(ax, PI); }
    V3 c = cross(a, b); Q q{c.x, c.y, c.z, 1 + d}; float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}

// ---------------------------------------------------------------- 4x4 matrix
// Row-major storage, column-vector convention: p' = M * p. m[r][c].
struct M4 {
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    M4 operator*(const M4& b) const {
        M4 r; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
            r.m[i][j] = m[i][0] * b.m[0][j] + m[i][1] * b.m[1][j] + m[i][2] * b.m[2][j] + m[i][3] * b.m[3][j]; }
        return r;
    }
    V3 point(V3 p) const { return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3], m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3], m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3]}; }
    V3 dir(V3 p) const { return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z, m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z}; }
    V3 origin() const { return {m[0][3], m[1][3], m[2][3]}; }
    static M4 translate(V3 t) { M4 r; r.m[0][3] = t.x; r.m[1][3] = t.y; r.m[2][3] = t.z; return r; }
    static M4 scale(V3 s) { M4 r; r.m[0][0] = s.x; r.m[1][1] = s.y; r.m[2][2] = s.z; return r; }
    static M4 rotate(Q q) {
        M4 r; float x = q.x, y = q.y, z = q.z, w = q.w;
        r.m[0][0] = 1 - 2 * (y * y + z * z); r.m[0][1] = 2 * (x * y - z * w); r.m[0][2] = 2 * (x * z + y * w);
        r.m[1][0] = 2 * (x * y + z * w); r.m[1][1] = 1 - 2 * (x * x + z * z); r.m[1][2] = 2 * (y * z - x * w);
        r.m[2][0] = 2 * (x * z - y * w); r.m[2][1] = 2 * (y * z + x * w); r.m[2][2] = 1 - 2 * (x * x + y * y);
        return r;
    }
    static M4 trs(V3 t, Q q, V3 s = {1, 1, 1}) { return translate(t) * rotate(q) * scale(s); }
    static M4 lookAt(V3 eye, V3 target, V3 up) {
        V3 f = normalize(target - eye), s = normalize(cross(f, up)), u = cross(s, f); M4 r;
        r.m[0][0] = s.x; r.m[0][1] = s.y; r.m[0][2] = s.z; r.m[0][3] = -dot(s, eye);
        r.m[1][0] = u.x; r.m[1][1] = u.y; r.m[1][2] = u.z; r.m[1][3] = -dot(u, eye);
        r.m[2][0] = -f.x; r.m[2][1] = -f.y; r.m[2][2] = -f.z; r.m[2][3] = dot(f, eye);
        return r;
    }
    static M4 ortho(float l, float r_, float b, float t, float n, float f) {
        // D3D clip space (z in 0..1), view space looks down -z.
        M4 r; r.m[0][0] = 2 / (r_ - l); r.m[0][3] = -(r_ + l) / (r_ - l);
        r.m[1][1] = 2 / (t - b); r.m[1][3] = -(t + b) / (t - b);
        r.m[2][2] = -1 / (f - n); r.m[2][3] = -n / (f - n); return r;
    }
    M4 transposed() const { M4 r; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) r.m[i][j] = m[j][i]; return r; }
};

// Affine inverse (general 3x3 part).
inline M4 inverseAffine(const M4& a) {
    const auto& m = a.m; M4 r;
    float det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    float id = 1.f / det;
    r.m[0][0] = (m[1][1] * m[2][2] - m[1][2] * m[2][1]) * id; r.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * id; r.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * id;
    r.m[1][0] = (m[1][2] * m[2][0] - m[1][0] * m[2][2]) * id; r.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * id; r.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * id;
    r.m[2][0] = (m[1][0] * m[2][1] - m[1][1] * m[2][0]) * id; r.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * id; r.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * id;
    V3 t = {m[0][3], m[1][3], m[2][3]};
    r.m[0][3] = -(r.m[0][0] * t.x + r.m[0][1] * t.y + r.m[0][2] * t.z);
    r.m[1][3] = -(r.m[1][0] * t.x + r.m[1][1] * t.y + r.m[1][2] * t.z);
    r.m[2][3] = -(r.m[2][0] * t.x + r.m[2][1] * t.y + r.m[2][2] * t.z);
    return r;
}

// Rigid frame (rotation + translation) used by skeletons.
struct Frame {
    V3 p{}; Q q{};
    Frame operator*(const Frame& c) const { return {p + q.rotate(c.p), q * c.q}; }
    V3 point(V3 v) const { return p + q.rotate(v); }
    M4 matrix(V3 s = {1, 1, 1}) const { return M4::trs(p, q, s); }
};

// sRGB hex -> linear RGB.
inline V3 rgb(uint32_t hex) {
    auto c = [](uint32_t v) { float s = v / 255.f; return s <= .04045f ? s / 12.92f : std::pow((s + .055f) / 1.055f, 2.4f); };
    return {c((hex >> 16) & 255), c((hex >> 8) & 255), c(hex & 255)};
}

} // namespace wp
