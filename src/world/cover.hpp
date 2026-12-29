#pragma once
#include "bank.hpp"
#include "cover_style.hpp"
#include "ground_palette.hpp"
#include "ground_detail.hpp"
#include "terrain.hpp"

namespace world::cover {
using glm::vec2, glm::vec3, glm::vec4;
namespace ink = ground_palette;
namespace style = cover_style;

struct Class {
    vec3 tint;
    vec4 layers;
};

// USGS Annual NLCD classes. Forest and field keep different colors while
// sharing the organic surface. Open water receives the mineral bed below.
inline Class classify(std::uint8_t kind, float depth) {
    constexpr vec4 sand{1,0,0,0}, grass{0,1,0,0}, wetland{0,0,1,0}, built{0,0,0,1};
    switch (kind) {
        case 21: return {ink::park,grass};
        case 22: return {ink::suburb,built};
        case 23: return {ink::built,built};
        case 24: return {ink::dense,built};
        case 31: return {ink::sand,sand};
        case 41: case 42: case 43: return {ink::forest,grass};
        case 52: return {ink::scrub,grass};
        case 71: return {ink::grass,grass};
        case 81: return {ink::pasture,grass};
        case 82: return {ink::fields,grass};
        case 90: return {ink::wetland,wetland};
        case 95: return {ink::marsh,wetland};
        case 11: case 250:
            return {glm::mix(kind == 11 ? ink::silt : ink::shelf,ink::channel,
                             glm::smoothstep(0.f,ink::deep_m,depth)),sand};
        default: return {ink::channel,sand};
    }
}

struct Surface {
    float height;
    vec2 uv;
    vec3 tint;
    float developed;
};

// Share the projected surface between all four families. This costs
// no extra stream, per-tile map or draw call.
// Work in projected metres so the same site always has the same finish.
inline Surface paint(const Ground& site, int east, int north) {
    const vec2 at(east,north);
    const auto w = site.layers;
    const auto field = [at](vec3 span) {
        return detail::bank::field((at+span.z*vec2(at.y,-at.x))/vec2(span));
    };
    const float sand = w.x > 0 ? w.x*field(style::sand) : 0;
    const float grass = w.y > 0 ? w.y*field(style::grass) : 0;
    const float wetland = w.z > 0 ? w.z*field(style::wetland) : 0;
    float built = 0;
    if (w.w > 0) {
        const auto block = glm::floor((at+style::block.z*vec2(at.y,-at.x))/vec2(style::block));
        built = w.w*detail::noise(int(block.x),int(block.y));
    }
    const auto value = sand*style::shell + grass*style::shoots + wetland*style::reed + built*style::roof;
    const float speck = detail::noise(east,north)*ink::land_variation;
    // Orient the surface in metres, with V south. Small, smooth variations
    // in local scale hide the repeating footprint. Neither UV nor the warp
    // depends on the terrain grid currently available or on a render origin.
    namespace d = ground_detail;
    const vec2 world(at.x+d::axis*at.y,d::axis*at.x-at.y);
    const auto offset=vec2(detail::bank::field(world/d::drift_m),
                           detail::bank::field((world+vec2(d::offset_m,0))/d::drift_m));
    const auto uv=(world+d::warp_m*offset)/(d::pixels*d::metres_per_pixel);
    const auto color = site.tint*(1.f+speck+value);
    return {site.elevation,uv,glm::clamp(color,vec3(0),vec3(1)),w.w};
}
} // namespace world::cover
