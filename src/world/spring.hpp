#pragma once
#include "bath.hpp"
#include "coasts.hpp"
#include "geo.hpp"
#include "scatter.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace world::spring {
using detail::xz, detail::circle;
using glm::vec2, glm::vec3;
namespace b = bath;

inline float edge(float a) {
    return 1.f + b::jagged*(std::cos(a*b::frequency.x) + std::sin(a*b::frequency.y) + std::sin(a*b::frequency.z));
}

inline vec2 pool(float a) { return circle(a)*xz(b::basin_m)*edge(a); }

inline vec2 ring(float a, float radius) {
    return circle(a)*radius*xz(b::outer_m)*edge(a);
}

inline float deck(float radius) {
    return std::lerp(b::coping_m,b::terrace_m,glm::smoothstep(b::flat,b::slope,radius))
           * (1.f-glm::smoothstep(b::slope,b::shore_edge,radius));
}

// A quiet inlet, separate from the opening film's bath. The shelf below
// is recessed into the terrain itself. A modeled floor sits at pool depth.
inline float height(vec2 p) {
    const auto q = p/xz(b::outer_m);
    if (glm::dot(q,q) > b::easement*b::easement) return 0;
    const auto rim = p/xz(b::basin_m);
    if (glm::dot(rim,rim) == 0 || glm::length(rim) < edge(std::atan2(rim.y,rim.x))) return 0;
    return deck(glm::length(q)/edge(std::atan2(q.y,q.x)));
}

inline float walkway(float east) {
    if (east <= b::ramp_end_m) return std::lerp(b::deck_m,b::pier_m,glm::smoothstep(b::start_m,b::ramp_end_m,east));
    if (east <= b::pier_end_m) return b::pier_m;
    const auto end = coasts::spring + vec3(b::end_m,0,b::boardwalk_z_m);
    const float grade = loofah::elevation(loofah::radius(end.x,end.z));
    return std::lerp(b::pier_m,grade+b::paver_gap_m,glm::smoothstep(b::pier_end_m,b::end_m,east));
}

inline vec3 board(float east) { return {east,walkway(east),b::boardwalk_z_m}; }
inline vec3 eave(float side) {
    return b::gallery + vec3(0,b::span_m.y,side*(b::span_m.z*.5f+b::eave_m));
}
inline constexpr vec3 peak = b::gallery + vec3(0,b::span_m.y+b::ridge_m,0);
inline constexpr float roofWidth = b::span_m.x + b::eave_m*2;
} // namespace world::spring
