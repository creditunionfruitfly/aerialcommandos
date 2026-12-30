#pragma once
#include "bank.hpp"
#include "cover_style.hpp"
#include "ground_palette.hpp"
#include "ground_detail.hpp"
#include "floodplain.hpp"
#include "river_grid.hpp"
#include "terrain.hpp"
#include "tile_encoding.hpp"

namespace world::cover {
using glm::vec2, glm::vec3, glm::vec4;
namespace ink = ground_palette;
namespace style = cover_style;

struct Class {
    vec3 tint;
    vec4 layers;
    float woody = 0;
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
        case 90: return {ink::wetland,wetland,1};
        case 95: return {ink::marsh,wetland};
        case 11: case 250:
            return {glm::mix(kind == 11 ? ink::silt : ink::shelf,ink::channel,
                             glm::smoothstep(0.f,ink::deep_m,depth)),sand};
        default: return {ink::channel,sand};
    }
}

inline Ground node(storage::Sample value, int spacing) {
    namespace code = tile_encoding;
    const float elevation = float(value.height) / code::height_scale;
    const auto material = classify(value.land,-elevation);
    const auto shore = (float(value.coast)-code::coast_bias)*float(spacing)/code::coast_scale;
    return {elevation,shore,material.tint,material.layers,material.woody};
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
inline float patchGrain(vec2 at,vec3 scale) {
    return detail::bank::field((at+scale.z*vec2(at.y,-at.x))/vec2(scale));
}

struct Marsh {
    vec3 tint{0};
    float crowns=0;
};

// At cruise the dark groups and straw-colored gaps must still read after
// the last individual crown has faded. Both use this projected footprint,
// including the irregular edge cut into the woods by the reeds.
inline Marsh marsh(const Ground& land,vec2 at,float reeds) {
    namespace m=floodplain;
    if (land.layers.z<=0 || land.shore>=0 || land.elevation<=0) return {};
    const auto margin=std::min({at.x-m::west_m,m::east_m-at.x,at.y-m::south_m,m::north_m-at.y});
    if (margin<=0) return {};
    const float fade=glm::smoothstep(0.f,m::fade_m,margin)*glm::smoothstep(0.f,m::dry_edge_m,-land.shore);
    const float broad=patchGrain(at,m::basin), grove=patchGrain(at,m::grove);
    const float open=glm::smoothstep(m::open_range.x,m::open_range.y,broad+m::open_range.z*grove+m::reed_blend*reeds);
    const float trees=glm::smoothstep(m::crown_range.x,m::crown_range.y,grove-m::crown_range.z*broad-reeds*m::reed_blend);
    const auto sedge=glm::mix(m::mud,m::sedge,open);
    const auto woods=glm::mix(m::sunlit,m::shade,trees);
    return {(sedge*(land.layers.z-land.woody)+woods*land.woody)*fade,trees*land.woody*fade};
}

inline Surface paint(const Ground& site, vec2 at) {
    const auto w = site.layers;
    const float sand = w.x > 0 ? w.x*patchGrain(at,style::sand) : 0;
    const float grass = w.y > 0 ? w.y*patchGrain(at,style::grass) : 0;
    const float reeds = w.z > 0 ? patchGrain(at,style::wetland) : 0;
    float built = 0;
    if (w.w > 0) {
        const auto block = glm::floor((at+style::block.z*vec2(at.y,-at.x))/vec2(style::block));
        built = w.w*detail::noise(int(block.x),int(block.y));
    }
    const auto value = sand*style::shell + grass*style::shoots + w.z*reeds*style::reed +
                       built*style::roof + marsh(site,at,reeds).tint;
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
