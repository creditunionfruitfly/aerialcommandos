#pragma once

#include "tampa.hpp"
#include "bridge_layout.hpp"
#include "bridge_facts.hpp"
#include "causeway.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <span>
#include <vector>

namespace world::tampa {
namespace line = bridge_layout;
namespace facts = bridge_facts;
using glm::vec2, glm::vec3;
constexpr float halfSpan = .5f * facts::main_span_m;
namespace traces {
#include "bridge_trace.inc"
} // namespace traces
inline constexpr auto& offsets = traces::alignment;

// Cubic Hermite interpolation in station/offset coordinates keeps the low
// curves tangent at every surveyed knot. It also preserves the owner's origin.
inline float lateral(float s, std::span<const vec2> survey = offsets) {
    const auto last = std::size(survey) - 1;
    const auto slope = [](vec2 a, vec2 b) { return (b.y - a.y) / (b.x - a.x); };
    if (s <= survey[0].x) return survey[0].y + (s - survey[0].x) * slope(survey[0], survey[1]);
    if (s >= survey[last].x) return survey[last].y + (s - survey[last].x) * slope(survey[last-1], survey[last]);
    const auto hi = std::size_t(std::ranges::upper_bound(survey, s, {}, &vec2::x) - survey.begin());
    const auto p = survey[hi-1], q = survey[hi];
    const float rise = q.x - p.x, u = (s - p.x) / rise;
    const float before = slope(survey[hi > 1 ? hi-2 : 0], q) * rise;
    const float after = slope(p, survey[std::min(last, hi+1)]) * rise;
    return std::lerp(p.y, q.y, u*u*(3-2*u)) + u * (1-u) * ((1-u)*before - u*after);
}

inline float bank(float s) { return s < 0 ? line::north_bank_m : line::south_bank_m; }
inline float tidalCut(float s) {
    const auto center = s < 0 ? causeway::north_cut_m : causeway::south_cut_m;
    const auto gap = s < 0 ? causeway::north_gap_m : causeway::south_gap_m;
    return std::abs(s-center) - gap;
}
inline float highLevel(float s) { return 1 - glm::smoothstep(halfSpan, line::transition_m, std::abs(s)); }
inline float deckDepth(float s) { return std::lerp(line::low_box_m, line::deck_depth_m, highLevel(s)); }
inline float profile(float s) {
    const float begin = bank(s) - line::ramp_m * causeway::bank_grade;
    const float low = std::lerp(line::low_deck_m, line::grade_m,
                                glm::smoothstep(begin, begin + line::ramp_m, std::abs(s)));
    const float landing = std::lerp(causeway::cut_level_m, low,
                                    glm::smoothstep(0.f, causeway::cut_ramp_m, tidalCut(s)));
    return std::lerp(landing, facts::clearance_m + line::deck_depth_m, highLevel(s));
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

inline Section surveyed(float s, float height, std::span<const vec2> survey) {
    const auto axis = glm::normalize(line::axis), transverse = vec3(axis.z, 0, -axis.x);
    const auto p = axis * s + lateral(s, survey) * transverse;
    const float tilt = lateral(s + .5f, survey) - lateral(s - .5f, survey);
    const auto along = glm::normalize(axis + tilt * transverse);
    return {s, {p.x, height, p.z}, {along.z, 0, -along.x}, along};
}

inline Section section(float s) { return surveyed(s, profile(s), offsets); }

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
        const auto center = sign < 0 ? causeway::north_cut_m : causeway::south_cut_m;
        const auto gap = sign < 0 ? causeway::north_gap_m : causeway::south_gap_m;
        // Place a full span over the center of both tidal cuts.
        const auto bays = unsigned(std::ceil((gap*2 + causeway::cut_ramp_m)/line::low_step_m)) | 1u;
        for (unsigned i = 0; i <= bays; ++i)
            emit(section(center + (float(i) - .5f*float(bays))*line::low_step_m), false, true);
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
