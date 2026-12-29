#pragma once
#include "crossing.hpp"

namespace world::tampa::approach {
namespace c = causeway;
using Strip = std::span<const vec3>;
inline constexpr std::array<Strip,4> keys{traces::bank_inlet, traces::bank_north,
                                         traces::bank_south, traces::bank_coast};
inline const auto axis = glm::normalize(vec2(line::axis.x,line::axis.z));
inline const vec2 side(axis.y,-axis.x);

inline vec2 position(float s, float x) { return axis*s + side*x; }
inline vec2 localPoint(vec2 at) {
    const auto center = bridge();
    const auto d = at-vec2(center.x,center.z);
    return {glm::dot(d,axis),glm::dot(d,side)};
}

// At each measured station, keep the two banks independent. The main road
// stays centered on its own survey even where trees occupy a wide turnout.
inline vec2 limits(Strip key, float s) {
    const auto high = std::clamp<std::ptrdiff_t>(
        std::ranges::upper_bound(key,s,{},&vec3::x)-key.begin(),1,std::ptrdiff_t(key.size()-1));
    const auto a = key[std::size_t(high)-1], b = key[std::size_t(high)];
    const auto x = glm::mix(vec2(a.y,a.z),vec2(b.y,b.z),glm::clamp((s-a.x)/(b.x-a.x),0.f,1.f));
    const float u = s/c::wobble_m;
    return x + c::edge_m*vec2(std::sin(u),std::cos(u));
}

inline float depth(Strip key, float s, vec2 banks, float x) {
    return std::min({s-key.front().x, key.back().x-s, x-banks.x, banks.y-x});
}

inline float elevation(float inland) {
    if (inland < 0) return inland * c::shelf_deep_m / c::shelf_m;
    if (inland < c::foreshore_m) return inland * c::base_m / c::foreshore_m;
    return std::lerp(c::base_m,c::crown_m,glm::smoothstep(c::foreshore_m,c::open_m,inland));
}

// The authored apron is independent of the changing tile resolution. Keep
// the substrate down through the surveyed edges and both tidal cuts.
inline float grade(vec2 point, float floor, bool substrate) {
    const auto center = bridge();
    if (std::abs(point.x-center.x) > line::reserve_m || std::abs(point.y-center.z) > line::reserve_m)
        return floor;
    const auto p = localPoint(point);
    float d = -line::reserve_m;
    for (const auto key : keys) {
        if (p.x < key.front().x-c::fade_m || p.x > key.back().x+c::fade_m) continue;
        d = std::max(d,depth(key,p.x,limits(key,p.x),p.y));
    }
    if (d >= 0) return substrate ? -c::foundation_m : elevation(d);
    if (tidalCut(p.x) < 0) d = std::max(d, c::watercourse_m-std::abs(p.y-lateral(p.x)));
    if (d <= -c::fade_m) return floor;
    const auto blend = glm::smoothstep(c::underlay_m,c::fade_m,-d);
    return std::lerp(std::min(floor,-c::foundation_m),floor,blend);
}
} // namespace world::tampa::approach
