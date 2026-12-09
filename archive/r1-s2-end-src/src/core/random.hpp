#pragma once
// Deterministic hashing and noise. shuffleKey is the original player's integer
// hash, kept bit-exact so seeds behave the same way.
#include "math.hpp"

namespace wp {

inline uint32_t shuffleKey(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
inline float hash01(uint32_t x) { return float(shuffleKey(x) & 0xffffffu) / float(0x1000000); }
inline float hashRange(uint32_t x, float a, float b) { return mix(a, b, hash01(x)); }
inline uint32_t hashCombine(uint32_t a, uint32_t b) { return shuffleKey(a ^ (b * 0x9e3779b9u + 0x7f4a7c15u)); }

// Value noise, 1D and 2D, smooth, deterministic.
inline float noise1(float x, uint32_t seed = 0) {
    float i = std::floor(x), f = x - i; uint32_t k = uint32_t(int32_t(i));
    float a = hash01(k ^ seed), b = hash01((k + 1) ^ seed); return mix(a, b, smoother(f)) * 2 - 1;
}
inline float noise2(float x, float y, uint32_t seed = 0) {
    float ix = std::floor(x), iy = std::floor(y), fx = x - ix, fy = y - iy;
    uint32_t X = uint32_t(int32_t(ix)), Y = uint32_t(int32_t(iy));
    auto h = [&](uint32_t a, uint32_t b) { return hash01(hashCombine(a, b) ^ seed); };
    float u = smoother(fx), v = smoother(fy);
    return mix(mix(h(X, Y), h(X + 1, Y), u), mix(h(X, Y + 1), h(X + 1, Y + 1), u), v) * 2 - 1;
}
inline float fbm2(float x, float y, int oct, uint32_t seed = 0) {
    float s = 0, a = .5f, f = 1;
    for (int i = 0; i < oct; i++) { s += a * noise2(x * f, y * f, seed + i * 131u); f *= 2.03f; a *= .5f; }
    return s;
}

// Tiny deterministic PRNG for build-time scattering.
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(shuffleKey(seed + 0x51ed27u)) {}
    uint32_t next() { s = s * 1664525u + 1013904223u; return shuffleKey(s); }
    float uni() { return float(next() & 0xffffffu) / float(0x1000000); }
    float range(float a, float b) { return mix(a, b, uni()); }
    int below(int n) { return int(next() % uint32_t(n)); }
};

} // namespace wp
