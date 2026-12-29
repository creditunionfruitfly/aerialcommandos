#pragma once
#include <cmath>
#include <cstdint>

namespace world::detail {
// Integer-only mixing, identical on the two targets, for repeatable prop placement.
inline std::uint32_t mixBits(std::uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

struct Random {
    std::uint32_t index;
    float unit() { return float(mixBits(++index) >> 8) / float(1 << 24); }
    float range(float low, float high) { return std::lerp(low, high, unit()); }
};
} // namespace world::detail
