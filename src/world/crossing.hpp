#pragma once

#include "tampa.hpp"
#include "bridge_layout.hpp"
#include "bridge_facts.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <vector>

namespace world::tampa {
namespace line = bridge_layout;
namespace facts = bridge_facts;
using glm::vec2, glm::vec3;
constexpr float halfSpan = .5f * facts::main_span_m;
constexpr vec2 offsets[] = {
#include "bridge_trace.inc"
};

// Cubic Hermite interpolation in station/offset coordinates keeps the low
// curves tangent at every surveyed knot. It also preserves the owner's origin.
inline float lateral(float s) {
    const auto last = std::size(offsets) - 1;
    const auto slope = [](vec2 a, vec2 b) { return (b.y - a.y) / (b.x - a.x); };
    if (s <= offsets[0].x) return offsets[0].y + (s - offsets[0].x) * slope(offsets[0], offsets[1]);
    if (s >= offsets[last].x) return offsets[last].y + (s - offsets[last].x) * slope(offsets[last-1], offsets[last]);
    const auto hi = std::size_t(std::ranges::upper_bound(offsets, s, {}, &vec2::x) - offsets);
    const auto p = offsets[hi-1], q = offsets[hi];
    const float rise = q.x - p.x, u = (s - p.x) / rise;
    const float before = slope(offsets[hi > 1 ? hi-2 : 0], q) * rise;
    const float after = slope(p, offsets[std::min(last, hi+1)]) * rise;
    return std::lerp(p.y, q.y, u*u*(3-2*u)) + u * (1-u) * ((1-u)*before - u*after);
}

inline float bank(float s) { return s < 0 ? line::north_bank_m : line::south_bank_m; }
inline float highLevel(float s) { return 1 - glm::smoothstep(halfSpan, line::transition_m, std::abs(s)); }
inline float deckDepth(float s) { return std::lerp(line::low_box_m, line::deck_depth_m, highLevel(s)); }
inline float profile(float s) {
    const float low = std::lerp(line::low_deck_m, line::grade_m,
                                glm::smoothstep(bank(s), bank(s) + line::ramp_m, std::abs(s)));
    return std::lerp(low, facts::clearance_m + line::deck_depth_m, highLevel(s));
}

struct Section {
    float s;
    vec3 at, right, along;
    vec3 point(float width, float rise, float advance = 0) const {
        return at + width * right + vec3(0, rise, 0) + advance * along;
    }
    vec3 site(float width, float y, float advance = 0) const {
        auto p = at + width * right + advance * along;
        p.y = y;
        return p;
    }
};

inline Section section(float s) {
    const auto axis = glm::normalize(line::axis), transverse = vec3(axis.z, 0, -axis.x);
    const auto p = axis * s + lateral(s) * transverse;
    const float tilt = lateral(s + .5f) - lateral(s - .5f);
    const auto along = glm::normalize(axis + tilt * transverse);
    return {s, {p.x, profile(s), p.z}, {along.z, 0, -along.x}, along};
}

inline const std::vector<Section>& stations() {
    static const auto assembled = [] {
        std::vector<Section> road;
        for (float s = offsets[0].x; s < offsets[std::size(offsets)-1].x; s += line::step_m)
            road.push_back(section(s));
        road.push_back(section(offsets[std::size(offsets)-1].x));
        return road;
    }();
    return assembled;
}

template<class F> void piers(F&& emit) {
    for (float sign : {-1.f, 1.f}) {
        emit(section(sign * halfSpan), true, false);
        float distance = halfSpan + line::stay_span_m;
        emit(section(sign * distance), false, false);
        for (unsigned i = 0; i < unsigned(line::high_bays); ++i) {
            distance += line::high_step_m;
            emit(section(sign * distance), false, false);
        }
        for (unsigned i = 0; i < unsigned(line::mid_bays); ++i) {
            distance += line::mid_step_m;
            emit(section(sign * distance), false, false);
        }
        for (distance += line::low_step_m; distance <= bank(sign); distance += line::low_step_m)
            emit(section(sign * distance), false, true);
    }
}

template<class F> void stays(F&& emit) {
    for (float s : {-halfSpan, halfSpan}) {
        const auto tower = section(s);
        for (float sign : {-1.f, 1.f}) {
            for (unsigned i = 0; i < unsigned(line::stay_count); ++i) {
                const float f = float(i) / (line::stay_count - 1);
                const float along = sign * std::lerp(line::stay_inner_m, line::stay_deck_m, f);
                const auto foot = section(s + along).point(0, line::stay_height_m);
                const auto y = std::lerp(tower.at.y + line::stay_from_m, facts::height_m - line::stay_top_m, f);
                emit(tower.site(0, y), foot);
            }
        }
    }
}
} // namespace world::tampa
