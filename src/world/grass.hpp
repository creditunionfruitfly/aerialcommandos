#pragma once
#include "airfield.hpp"
#include "bank.hpp"
#include "loofah_cover.hpp"
#include "surface.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <algorithm>

namespace world::detail::grass {
namespace turf = loofah_cover;

using bank::field;

inline vec2 warp(vec2 p) {
    const auto d = p / turf::drift_m;
    return {field(d), field(vec2(d.y, -d.x))};
}

inline float moisture(vec2 p) {
    const auto v = p + warp(p) * turf::drift_m;
    float amount = 0;
    for (int i = 0; i < 3; ++i) amount += field(v / turf::frequencies_m[i]) * turf::weights[i];
    return glm::clamp(.5f + amount * 2.f, 0.f, 1.f);
}

inline vec3 tint(vec2 p, float radius) {
    const float n = moisture(p);
    const float fleck = noise(int(p.x), int(p.y));
    const float border = n - .5f + turf::rough * fleck;
    const float coast = radius + border * turf::envelope;
    const float shell = glm::smoothstep(turf::beach_edge, turf::beach_edge + turf::salt_width, coast);
    const float mud = glm::smoothstep(turf::beach_edge - turf::shells, turf::beach_edge, coast);
    const float salt = glm::smoothstep(1.f - turf::salt_width, 1.f, radius);
    const float fieldEdge = std::max(std::abs(p.x) - turf::lawn_width_m,
                                     std::abs(p.y) - turf::lawn_depth_m);
    const float cleared = 1 - glm::smoothstep(0.f, turf::lawn_feather_m, fieldEdge + border * turf::drift_m);
    const float grain = 1 + fleck * turf::fleck;
    const auto natural = glm::mix(glm::mix(turf::low, turf::middle, glm::smoothstep(0.f, .5f, n)),
                                  turf::reeds, glm::smoothstep(.52f, 1.f, n));
    const float stripe = std::sin(p.x / turf::lane_pitch_m * turn) * turf::rough + border;
    const auto mown = glm::mix(turf::mown, turf::dry, glm::clamp(stripe, 0.f, 1.f));
    const auto patch = glm::mix(natural, mown, cleared);
    if (mud == 0 && salt == 0) return patch * grain;
    const auto shore = bank::at(p, radius);
    const auto rim = glm::mix(littoral::reed, turf::silt, shore.shell);
    const auto beach = glm::mix(rim, airfield::shell_sand, shore.shell);
    const auto sandy = glm::mix(glm::mix(patch, rim, mud), beach, shell);
    const float strand = 1 - glm::smoothstep(0.f, littoral::margin_m, -shore.distance);
    return glm::mix(sandy, bank::wet(shore), std::max(strand, salt)) * grain;
}

inline vec2 uv(vec2 p) {
    const auto turnAxis = circle(turf::rotation);
    const auto side = vec2(turnAxis.y, -turnAxis.x);
    return vec2(glm::dot(p, turnAxis), glm::dot(p, side)) / surface::breakup_m + warp(p) * turf::warp_uv;
}
} // namespace world::detail::grass
