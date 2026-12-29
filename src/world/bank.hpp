#pragma once
#include "airfield.hpp"
#include "littoral.hpp"
#include "scatter.hpp"
#include <algorithm>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace world::detail::bank {
namespace b = littoral;

inline float field(vec2 p) {
    const auto cell = glm::floor(p);
    const int i = int(cell.x), j = int(cell.y);
    const auto w = glm::smoothstep(vec2(0), vec2(1), p - cell);
    return std::lerp(std::lerp(noise(i,j), noise(i+1,j), w.x),
                     std::lerp(noise(i,j+1), noise(i+1,j+1), w.x), w.y);
}

struct Profile {
    float shell;
    float drift;
    float distance;
    float span;
};

// Project onto the same point on shore from either side. Shell deposits
// favor convex points facing the wind. Reeds gather in sheltered inlets.
inline Profile at(vec2 p, float radius) {
    const auto edge = p / radius;
    const float bulge = glm::length(edge / vec2(airfield::island_east_m, airfield::island_south_m)) - 1;
    const float wind = glm::dot(glm::normalize(edge), xz(b::windward));
    const float drift = field(edge / b::fine_m);
    const float mix = field(edge / b::coarse_m) * b::coarse_gain + b::fine_gain * drift;
    const float exposure = mix + b::point_factor * bulge + b::wind_factor * wind;
    const float shell = glm::smoothstep(b::exposed_low, b::exposed_high, exposure);
    const float distance = (radius - airfield::water) * glm::length(edge);
    const float span = std::lerp(b::shelf_min_m, b::shelf_max_m, shell) + b::width_scatter_m * drift;
    return {shell, drift, distance, span};
}

inline vec3 wet(Profile bank) {
    return glm::mix(b::silt, airfield::wet_sand, bank.shell) * (1 + b::darken * bank.drift);
}

inline vec3 bottom(Profile bank, float weeds) {
    const auto peat = glm::mix(b::peat, b::weed, .5f + weeds);
    const auto bed = glm::mix(peat, airfield::shelf_hue, b::shoal_strength * bank.shell);
    const float outer = glm::smoothstep(0.f, b::taper_m, bank.distance);
    return glm::mix(wet(bank), bed, outer) * (1 + b::coarse_weed * weeds);
}
} // namespace world::detail::bank
