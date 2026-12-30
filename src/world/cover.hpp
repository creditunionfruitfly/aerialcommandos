#pragma once
#include "bank.hpp"
#include "cover_style.hpp"
#include "ground_palette.hpp"
#include "ground_detail.hpp"
#include "river_grid.hpp"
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

inline vec2 shift(vec2 world) {
    namespace d = ground_detail;
    return d::warp_m*vec2(detail::bank::field(world/d::drift_m),
                          detail::bank::field((world+vec2(d::offset_m,0))/d::drift_m));
}

inline vec2 coordinates(vec2 at) {
    // Orient the surface in metres, with V south. Small, smooth variations
    // in local scale hide the repeating footprint. Neither UV nor the warp
    // depends on the terrain grid currently available or on a render origin.
    namespace d = ground_detail;
    const vec2 world(at.x+d::axis*at.y,d::axis*at.x-at.y);
    return (world+shift(world))/(d::pixels*d::metres_per_pixel);
}

// Share the projected surface between all four families. This costs
// no extra stream, per-tile map or draw call.
// Work in projected metres so the same site always has the same finish.
inline Surface paint(const Ground& site, vec2 at) {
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
    const float speck = detail::noise(int(at.x),int(at.y))*ink::land_variation;
    namespace d = ground_detail;
    const auto uv=coordinates(at);
    const auto color = site.tint*(1.f+speck+value);
    // A low but dry neighborhood should keep the same surface detail as
    // upland streets. Only the interval below the lowest encoded dry
    // grade loses parcel contrast. The submerged floor has its own fade.
    const auto dry=glm::smoothstep(0.f,d::dry_taper_m,site.elevation);
    return {site.elevation,uv,glm::clamp(color,vec3(0),vec3(1)),w.w*dry};
}

inline Surface paint(const Ground& site,int east,int north) {
    return paint(site,vec2(east,north));
}

// Match the aerial mix of a streamed tile at the edge, then let the finer
// local survey and hand-built streets take over through an irregular margin.
// The position, grade and cover classification do not move during the fade.
inline Surface district(Ground land,Projected at,vec3 measured,float gain,float inner,float shadow) {
    namespace d=ground_detail;
    const auto photo=measured*measured;
    const auto edge=glm::mix(land.tint,photo*ink::color_gain,ink::color_mix);
    const auto center=photo*(gain*gain/d::submerged)*shadow;
    land.tint=glm::mix(edge,center,inner*d::core_mix);
    auto surface=paint(land,vec2(float(at.east),float(at.north)));
    surface.developed*=std::lerp(1.f,d::core_gain,inner);
    return surface;
}
// Transition from the measured mineral bed to the local river material.
// Reuse the same tint on both surfaces wherever the submerged meshes cross.
inline vec3 channel(float margin) {
    namespace g=river_grid;
    return glm::mix(classify(11,g::bed_m).tint,g::water_ink,
                    glm::smoothstep(g::edge_m,ground_detail::district_edge_m,margin));
}

inline void channel(Surface& surface,float margin) {
    if (margin<=0 || surface.height>=0) return;
    const auto w=glm::smoothstep(0.f,river_grid::edge_m,margin);
    surface.tint=glm::mix(surface.tint,channel(margin),w);
    surface.developed*=1-w;
}
} // namespace world::cover
