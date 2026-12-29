#pragma once
#include "coasts.hpp"
#include "central.hpp"
#include "urban_tint.hpp"
#include "eola_site.hpp"
#include "regions.hpp"
#include "scatter.hpp"
#include <algorithm>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <iterator>

// The projected chart pin defines the plan origin. Heights in this frame
// are offsets from the measured water surface, including on a stage rebase.
namespace world::eola {
namespace s = eola_site;
using glm::vec2, glm::vec3;
using detail::horizontal, detail::circle, detail::turn;
inline constexpr vec2 pin = sea::region::sea_eola;
inline constexpr vec3 reference{pin.x,0,pin.y};
inline constexpr vec3 center{pin.x,s::level_m,pin.y};
inline constexpr float radius[] = {
#include "eola_trace.inc"
};
inline constexpr int count = int(std::size(radius));
static_assert(count > 3 && int(s::rim_steps)%count == 0);
static_assert(s::extent_m >= coasts::lake_eola_m+s::blend_m);
static_assert(s::merge_m < s::end_m && s::end_m < s::retain_m);

inline float cityEdge(vec2 local) {
    constexpr vec2 corner{urban_tint::west_m,urban_tint::north_m};
    constexpr auto middle=corner+vec2(urban_tint::side*urban_tint::spacing_m*.5f);
    const auto delta=vec2(central::extent_east_m,central::extent_south_m)-glm::abs(local-middle);
    return std::min(delta.x,delta.y);
}

inline bool within(vec2 local) {
    return std::abs(local.x) < s::extent_m && std::abs(local.y) < s::extent_m;
}

// Circular Catmull-Rom interpolation keeps the shoreline and tree plan on
// the same smooth curve. The covered vertices always lie below the literal
// waterfront, even if a coarse grid spans the whole measured cove.
inline float shore(float angle) {
    const float x = (angle/turn-std::floor(angle/turn))*float(count);
    const int i = int(x);
    const float t = x-float(i);
    const float a = radius[(i+count-1)%count], b = radius[i%count];
    const float c = radius[(i+1)%count], d = radius[(i+2)%count];
    return b+.5f*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*b-a-3*c+d)));
}

inline float offset(vec2 local) {
    const float angle = local==vec2(0) ? 0.f : std::atan2(local.y,local.x);
    return glm::length(local)-shore(angle);
}

inline float profile(float d) {
    if (d<0) return -s::depth_m*glm::smoothstep(0.f,s::shoal_m,-d);
    return s::rise_m*glm::smoothstep(0.f,s::edge_m,d)+s::park_slope*d;
}

inline float underlay(float d, float height) {
    return std::lerp(s::level_m-s::sink_m,height,glm::smoothstep(s::reserve_m,s::merge_m,d));
}

// A short western landing and three finger piers. Reuse the same oriented
// spans in the render mesh and the aircraft sweeps.
template<class Add>
void landing(Add add) {
    const float angle = glm::radians(s::quay_deg);
    const auto land = circle(angle);
    const auto across = vec2(-land.y,land.x);
    const auto outer = land*(shore(angle)-s::quay_m);
    const auto end = outer+land*(s::quay_m+s::edge_m);
    const float y = s::quay_rise_m;
    add(horizontal(outer,y),horizontal(end,y),s::quay_width_m);
    const float half = s::slip_pitch_m*(s::slips-1)*.5f;
    const float reach = half+s::slip_width_m*.5f;
    const auto line = outer-land*(s::slip_width_m*.5f);
    add(horizontal(line-across*reach,y),horizontal(line+across*reach,y),s::slip_width_m);
    for (int i=0; i<int(s::slips); ++i) {
        const auto from = outer+across*(s::slip_pitch_m*float(i)-half)-land*s::slip_width_m;
        add(horizontal(from,y),horizontal(from-land*s::slip_m,y),s::slip_width_m);
    }
}
} // namespace world::eola
