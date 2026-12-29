#include "sea.hpp"
#include "sea_field.hpp"
#include "waves.hpp"
#include "regions.hpp"
#include "coasts.hpp"

#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <vector>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace world::sea {
namespace {
using namespace region;
constexpr std::uint16_t runs[] = {
#include "coast.inc"
};
constexpr int side = int(coasts::raster_size);

float springWeight(glm::vec2 at) {
    return 1.f - glm::smoothstep(coasts::spring_m, coasts::spring_edge_m,
                                glm::length(at - glm::vec2(coasts::spring.x, coasts::spring.z)));
}

float stillness(glm::vec2 at) {
    const auto eola = 1.f - glm::smoothstep(coasts::lake_eola_m, coasts::lake_edge_m, glm::length(at - sea_eola));
    return std::max(eola, springWeight(at));
}

float connected(glm::vec2 uv) {
    // Match the R8 GPU texture including its half-texel border clamp.
    const auto p = glm::clamp(uv * coasts::raster_size - .5f, 0.f, coasts::raster_size - 1.f);
    const int x = std::min(int(p.x), side - 2), z = std::min(int(p.y), side - 2);
    const auto mask = coastMask();
    const auto row = [&](int y) {
        const auto i = std::size_t(y * side + x);
        return std::lerp(float(mask[i]), float(mask[i+1]), p.x - float(x));
    };
    return std::lerp(row(z), row(z+1), p.y - float(z)) / 255.f;
}

Medium mix(const Medium& a, const Medium& b, float t) {
    return {glm::mix(a.deep, b.deep, t), glm::mix(a.shelf, b.shelf, t),
            glm::mix(a.absorption, b.absorption, t), glm::mix(a.reflection, b.reflection, t)};
}
} // namespace

std::span<const std::uint8_t> coastMask() {
    static const auto mask = [] {
        std::vector<std::uint8_t> pixels;
        pixels.reserve(side * side);
        for (auto run : runs) {
            const auto length = std::size_t(run & 255);
            if (!length || pixels.size() + length > side * side) throw std::runtime_error("Invalid coast run");
            pixels.insert(pixels.end(), length, std::uint8_t(run >> 8));
        }
        if (pixels.size() != side * side) throw std::runtime_error("Incomplete coast mask");
        return pixels;
    }();
    return mask;
}

Palette palette(glm::vec2 at) {
    const auto uv = (at + sea_chart) / sea_extent_m;
    const auto p = glm::clamp(uv, 0.f, 1.f) * 2.f - 1.f;
    const auto nw = seaNorthWest({p.x, -p.y});
    const float coast = connected(uv);
    const float north = glm::smoothstep(coasts::north_start_deg, coasts::north_end_deg, nw.x);
    const float west = glm::smoothstep(coasts::west_start_deg, coasts::west_end_deg, nw.y);
    const float bend = glm::smoothstep(coasts::bend_start_deg, coasts::bend_end_deg, nw.x);
    const float brown = std::lerp(north, 1.f, west * bend);
    const auto ocean = mix(sea_gulf, sea_atlantic, brown);
    const auto inland = mix(sea_lake, sea_bath, springWeight(at));
    return {nw, coast, brown, stillness(at), mix(inland, ocean, coast)};
}

glm::vec3 displacement(glm::vec2 rest, double seconds) {
    const float blend = glm::smoothstep(sea_field::inner_m, sea_field::outer_m, glm::length(rest));
    // Bend the carrier coordinates in world metres before sampling the
    // short, periodic phases. Opposing wind waves trade strength across
    // moving bands, so the same patch never repeats one tile away.
    using namespace sea_field;
    const auto front = [&](glm::vec3 axis) {
        return std::sin(glm::dot(rest, glm::vec2(axis)) - float(seconds)*axis.z);
    };
    const auto x=front(front_east), z=front(front_south), wide=front(front_wide);
    const glm::vec2 bend = glm::vec2(x,z)*glm::vec2(bend_m) + glm::vec2(wide,-wide)*bend_m.z;
    const auto p = glm::fract(rest / period_m) * period_m + bend;
    const float common=envelope.x + envelope.y*wide, cross=envelope.z*x*z;
    glm::vec3 result(0);
    for (const auto& wave : table::waves) {
        const float phase = wave.k * (p.x * wave.east + p.y * wave.south) + wave.phase;
        const float strength = common + (wave.east > 0 ? cross : -cross);
        const auto sample = [&](float a, float omega) {
            a *= strength;
            const float t = phase - omega * float(seconds);
            const float offset = wave.q * a * std::cos(t);
            return glm::vec3(offset * wave.east, a * std::sin(t), offset * wave.south);
        };
        if (blend == 0.f) result += sample(wave.lake, wave.slow);
        else if (blend == 1.f) result += sample(wave.gulf, wave.fast);
        else result += glm::mix(sample(wave.lake, wave.slow), sample(wave.gulf, wave.fast), blend);
    }
    return result * (1.f - stillness(rest));
}

float height(glm::vec2 at, double seconds) {
    auto rest = at;
    for (int i = 0; i < int(sea_field::iterations); ++i) {
        const auto moved = displacement(rest, seconds);
        rest = at - glm::vec2(moved.x, moved.z);
    }
    return displacement(rest, seconds).y;
}
} // namespace world::sea
