#pragma once

#include "river_grid.hpp"
#include "ground_detail.hpp"
#include "tampa.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>

namespace world::tampa::river {
namespace g = river_grid;
using glm::vec2, glm::vec3;
inline constexpr unsigned side = unsigned(g::side);
inline constexpr float across = float(side-1)*g::step_m;
inline constexpr vec2 corner(g::west_m,g::north_m);
static_assert(std::has_single_bit(side) && side>=4);

struct Sample {
    std::uint16_t code;
    bool wet() const { return (code>>8)==0; }
    unsigned tone() const { return (code>>4)&15u; }
    float border() const { return float(code&15u)*g::step_m; }
    float height() const {
        if (wet()) return -g::bed_m;
        return std::lerp(g::wall_m, float(code>>8)/g::height_scale,
                         glm::smoothstep(g::step_m, g::shelf_m, border()));
    }
};
Sample cell(unsigned column,unsigned row);

inline vec2 position(unsigned x, unsigned z) { return corner + vec2(x,z)*g::step_m; }
inline vec2 relative(vec2 point) {
    const auto center=city();
    return point-vec2(center.x,center.z);
}
inline float margin(vec2 at) {
    const auto p = at-corner;
    return std::min({p.x,p.y,across-p.x,across-p.y});
}

// The field is small enough to keep in memory before any regional requests.
// Ramp down the outermost ring to overlap the moving terrain in either LOD.
inline float level(unsigned x, unsigned z) {
    const float blend=glm::smoothstep(0.f,g::edge_m,margin(position(x,z)));
    return cell(x,z).height()-g::overlap_m*(1.f-blend);
}

inline float surface(vec2 at) {
    const auto p=glm::clamp((at-corner)/g::step_m,vec2(0),vec2(float(side-1)));
    const auto x=std::min(unsigned(p.x),side-2);
    const auto z=std::min(unsigned(p.y),side-2);
    const float dx=p.x-float(x),dz=p.y-float(z);
    return std::lerp(std::lerp(level(x,z),level(x+1,z),dx),
                     std::lerp(level(x,z+1),level(x+1,z+1),dx),dz);
}

inline float grade(vec2 point,float terrain,bool underlay) {
    const auto local=relative(point);
    const auto edge=margin(local);
    if (edge<=0) return terrain;
    const auto blend=glm::smoothstep(g::edge_m-g::shelf_m,g::edge_m,edge);
    const auto top=surface(local);
    // The regional mesh stays visible beyond the detailed city's horizon.
    // Leave its dry banks above water when the urban surface is culled.
    const auto below=top>0 ? std::max(top-g::depress_m,top*g::horizon_ratio) : top-g::depress_m;
    // A submerged mesh overlap can show through clear water. Let the
    // surveyed bay floor recede over the full shoulder. Never raise or
    // sink a shoreline, a dry vertex or the flight collision surface.
    if (underlay && terrain<0 && top<0)
        return std::lerp(terrain,std::min(terrain,below),
                         glm::smoothstep(g::edge_m,ground_detail::district_edge_m,edge));
    const auto low=std::lerp(terrain,std::min(terrain,below),blend);
    return underlay ? low : std::max(top,low);
}
} // namespace world::tampa::river
