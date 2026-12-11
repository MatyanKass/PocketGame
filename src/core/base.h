// PocketGames — offline 2D game collection. Copyright (c) 2026 MatyanKass. Apache-2.0.
#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace pg {

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float len() const { return std::sqrt(x * x + y * y); }
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// Colors are packed as 0xAABBGGRR (byte order R,G,B,A in memory) — matches GL_UNSIGNED_BYTE RGBA.
using Color = uint32_t;
constexpr Color rgb(uint32_t hex, uint8_t a = 255) {
    return (uint32_t(a) << 24) | ((hex & 0xFF) << 16) | (hex & 0xFF00) | ((hex >> 16) & 0xFF);
}
inline Color withAlpha(Color c, float a) {
    uint32_t al = uint32_t(std::clamp(a, 0.f, 1.f) * float(c >> 24) + 0.5f);
    return (c & 0x00FFFFFF) | (al << 24);
}
inline Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    Color r = 0;
    for (int i = 0; i < 32; i += 8) {
        float va = float((a >> i) & 0xFF), vb = float((b >> i) & 0xFF);
        r |= uint32_t(va + (vb - va) * t + 0.5f) << i;
    }
    return r;
}

template <class T> T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Small deterministic RNG (xorshift64*). Same seed -> same game on every device.
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ull) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return uint32_t((s * 0x2545F4914F6CDD1Dull) >> 32); }
    int range(int n) { return n <= 0 ? 0 : int(next() % uint32_t(n)); }
    float f01() { return float(next() >> 8) / 16777216.f; }
    bool chance(float p) { return f01() < p; }
};

// Flat-minimal palette shared by all games.
namespace pal {
constexpr Color bg      = rgb(0xF3F2EF);
constexpr Color panel   = rgb(0xFFFFFF);
constexpr Color ink     = rgb(0x1F2329);
constexpr Color inkSoft = rgb(0x6B7280);
constexpr Color line    = rgb(0xD9D7D2);
constexpr Color blue    = rgb(0x3B7DDD);
constexpr Color green   = rgb(0x3FA66B);
constexpr Color orange  = rgb(0xE8893A);
constexpr Color red     = rgb(0xD9534F);
constexpr Color violet  = rgb(0x7E62D6);
constexpr Color teal    = rgb(0x2AA3A3);
constexpr Color yellow  = rgb(0xE9B949);
constexpr Color dark    = rgb(0x22262C);
}

} // namespace pg
