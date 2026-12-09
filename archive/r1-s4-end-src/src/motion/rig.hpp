#pragma once
// Shared rig conventions (same as the original player):
//  * A model has up to 19 bind points (metres, rest space). Characters face +z; +x is
//    the character's LEFT. Ground/ice is y = 0.
//  * A Pose stores 17 bone frames that are ABSOLUTE in model space: a posed point is
//    bone.r * bindPoint + bone.offset (rotations are not compounded through parents).
//  * Local -> world: world + ry(yaw) * (p * scale).
#include "../core/math.hpp"
#include "../core/random.hpp"
#include <array>

namespace wp {

constexpr int kBones = 17;
constexpr int kBind = 19;
using Bind = std::array<V3, kBind>;

// Human joint indices.
enum J : int { PELVIS = 0, CHEST = 1, HEAD = 2, LHIP = 3, LKNEE = 4, LANKLE = 5, LSHOULDER = 6, LELBOW = 7, LWRIST = 8,
               RHIP = 9, RKNEE = 10, RANKLE = 11, RSHOULDER = 12, RELBOW = 13, RWRIST = 14, HAIRA = 15, HAIRB = 16, LSOLE = 17, RSOLE = 18 };

struct Pose {
    std::array<Frame, kBones> bones{};  // absolute model-space frames (applied to bind points)
    V3 world{};
    float yaw = 0, scale = 1;
    // Convenience: posed model-space point of bind point j carried by bone b.
    V3 local(const Bind& bind, int b, int j) const { return bones[size_t(b)].point(bind[size_t(j)]); }
    V3 toWorld(V3 local) const { return world + Q::ry(yaw).rotate(local * scale); }
    V3 at(const Bind& bind, int b, int j) const { return toWorld(local(bind, b, j)); }
    M4 rootMatrix() const { return M4::translate(world) * M4::rotate(Q::ry(yaw)) * M4::scale({scale, scale, scale}); }
};

// ---- helpers shared by all choreography (upstream semantics)
inline float gate(float t, float a, float b, float c, float d) { return ease((t - a) / (b - a)) * (1 - ease((t - c) / (d - c))); }
inline float curve(float t, float a, float b) { return ease((t - a) / (b - a)); }
inline float rampIntegral(float t, float d) {
    if (t <= 0) return 0; if (t >= d) return t - d * .5f; float u = t / d; return d * u * u * u * (1 - u * .5f);
}
inline float wrapf(float x, float d) { return x - d * std::floor(x / d); }
inline double wrapd(double x, double d) { return x - d * std::floor(x / d); }
inline float hashU(uint32_t u) { return float(shuffleKey(u) >> 8) / 16777216.f; }
inline float yawTo(V3 d) { return std::atan2(d.x, d.z); }
inline V3 forwardOf(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }

// attach(from, to, R): frame that rotates by R and sends bind point `from` to `to`.
inline Frame attach(V3 from, V3 to, Q r) { return {to - r.rotate(from), r}; }
inline Frame rigid(Q r, V3 pivotBind, V3 pivotPosed) { return attach(pivotBind, pivotPosed, r); }

// Rotation that maps bind segment (a->b, with bind pole) onto posed segment (pa->pb, with posed pole).
inline Q segmentRotation(V3 a, V3 b, V3 bindPole, V3 pa, V3 pb, V3 posedPole) {
    auto basis = [](V3 dir, V3 pole, V3& x, V3& y, V3& z) {
        y = normalize(dir); z = pole - y * dot(pole, y);
        if (length(z) < 1e-5f) z = std::fabs(y.x) < .9f ? cross(y, {1, 0, 0}) : cross(y, {0, 0, 1});
        z = normalize(z); x = cross(y, z);
    };
    V3 bx, by, bz, px, py, pz; basis(b - a, bindPole, bx, by, bz); basis(pb - pa, posedPole, px, py, pz);
    // R = P * B^T  (columns)
    M4 m;
    for (int r = 0; r < 3; r++) {
        float P[3][3] = {{px.x, py.x, pz.x}, {px.y, py.y, pz.y}, {px.z, py.z, pz.z}};
        float B[3][3] = {{bx.x, by.x, bz.x}, {bx.y, by.y, bz.y}, {bx.z, by.z, bz.z}};
        for (int c = 0; c < 3; c++) m.m[r][c] = P[r][0] * B[c][0] + P[r][1] * B[c][1] + P[r][2] * B[c][2];
    }
    // Matrix -> quaternion.
    float tr = m.m[0][0] + m.m[1][1] + m.m[2][2]; Q q;
    if (tr > 0) { float s = std::sqrt(tr + 1) * 2; q = {(m.m[2][1] - m.m[1][2]) / s, (m.m[0][2] - m.m[2][0]) / s, (m.m[1][0] - m.m[0][1]) / s, .25f * s}; }
    else if (m.m[0][0] > m.m[1][1] && m.m[0][0] > m.m[2][2]) { float s = std::sqrt(1 + m.m[0][0] - m.m[1][1] - m.m[2][2]) * 2; q = {.25f * s, (m.m[0][1] + m.m[1][0]) / s, (m.m[0][2] + m.m[2][0]) / s, (m.m[2][1] - m.m[1][2]) / s}; }
    else if (m.m[1][1] > m.m[2][2]) { float s = std::sqrt(1 + m.m[1][1] - m.m[0][0] - m.m[2][2]) * 2; q = {(m.m[0][1] + m.m[1][0]) / s, .25f * s, (m.m[1][2] + m.m[2][1]) / s, (m.m[0][2] - m.m[2][0]) / s}; }
    else { float s = std::sqrt(1 + m.m[2][2] - m.m[0][0] - m.m[1][1]) * 2; q = {(m.m[0][2] + m.m[2][0]) / s, (m.m[1][2] + m.m[2][1]) / s, .25f * s, (m.m[1][0] - m.m[0][1]) / s}; }
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return {q.x / l, q.y / l, q.z / l, q.w / l};
}

// Two-bone IK (law of cosines). Returns the middle joint position.
inline V3 chainMid(V3 root, V3 end, float l1, float l2, V3 pole) {
    V3 d = end - root; float dist = clamp(length(d), std::fabs(l1 - l2) + 1e-4f, l1 + l2 - 1e-4f);
    V3 u = normalize(d); V3 v = pole - u * dot(pole, u);
    if (length(v) < 1e-5f) v = std::fabs(u.y) < .9f ? cross(u, {0, 1, 0}) : V3{0, 0, 1};
    v = normalize(v);
    float along = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist);
    return root + u * along + v * std::sqrt(std::max(0.f, l1 * l1 - along * along));
}

// Solves a limb chain (bind joints a,b,c) so that a lands at `pa` and c reaches toward `target`.
// Writes bone frames for the upper and lower segment. Returns the reached end point.
inline V3 solveLimb(const Bind& bind, Pose& pose, int ja, int jb, int jc, int boneUpper, int boneLower, V3 pa, V3 target, V3 pole) {
    V3 a = bind[size_t(ja)], b = bind[size_t(jb)], c = bind[size_t(jc)];
    float l1 = length(b - a), l2 = length(c - b);
    V3 d = target - pa; float dl = length(d);
    if (dl > (l1 + l2) * .9995f) target = pa + d * ((l1 + l2) * .9995f / dl);
    V3 pb = chainMid(pa, target, l1, l2, pole);
    V3 pc = pb + normalize(target - pb) * l2;
    // Bind poles: the bend plane in bind space uses the same pole hint (rest limbs are nearly straight).
    Q ru = segmentRotation(a, b, pole, pa, pb, pole);
    Q rl = segmentRotation(b, c, pole, pb, pc, pole);
    pose.bones[size_t(boneUpper)] = attach(a, pa, ru);
    pose.bones[size_t(boneLower)] = attach(b, pb, rl);
    return pc;
}

} // namespace wp
