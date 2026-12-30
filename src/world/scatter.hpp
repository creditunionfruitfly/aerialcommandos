#pragma once
#include <cmath>
#include <cstdint>
#include <numbers>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace world::detail {
using glm::vec2, glm::vec3;
constexpr float turn = 2.f * std::numbers::pi_v<float>;
constexpr vec3 up{0, 1, 0};

inline vec2 circle(float t) { return {std::cos(t), std::sin(t)}; }
inline vec3 horizontal(vec2 v, float y = 0) { return {v.x, y, v.y}; }
inline vec2 xz(vec3 v) { return {v.x, v.z}; }

// Integer-only mixing, identical on the two targets, for repeatable prop placement.
inline std::uint32_t mixBits(std::uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

inline float noise(int x, int z) {
    return float(mixBits(std::uint32_t(x) + std::uint32_t(z) * 0x9e3779b9u) >> 8) / float(1 << 24) - .5f;
}

struct Random {
    std::uint32_t index;
    float unit() { return float(mixBits(++index) >> 8) / float(1 << 24); }
    float range(float low, float high) { return std::lerp(low, high, unit()); }
};
} // namespace world::detail
