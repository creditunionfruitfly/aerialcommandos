#pragma once
#include "levels.hpp"
#include "skyline.hpp"
#include "arcade.hpp"
#include "city_paint.hpp"
#include "city_windows.hpp"
#include <utility>

namespace world::detail::streetfront {
namespace a = arcade;
namespace d = district;
namespace paint = city_paint;
static_assert(a::sill_m+a::transom_m+a::frame_m<a::soffit_m);
static_assert(a::soffit_m+2*a::lintel_m<d::podium_height_m);
static_assert(a::reveal_m+a::frame_m<a::post_depth_m && a::post_depth_m<a::canopy_m);
static_assert(2.f*a::canopy_m<d::alley_m);

// A shallow return at each edge of the roof gives the sun a lip to catch.
// The original footprint and roof plane always remain behind this trim.
inline void coping(Layered& trim, const urban::Tier& tier, vec3 tint) {
    if (tier.skin == urban::Skin::copper || tier.skin == urban::Skin::zinc) return;
    const auto first=trim.mark();
    const auto point=[&](int i) {
        const auto outside=tier.corner(i,true);
        const auto inside=tier.building.at(tier.outline(i)*(tier.cap-a::cap_m),tier.high);
        return std::pair(outside,inside);
    };
    const auto h=up*a::coating_m;
    for (int i=0;i<tier.sides();++i) {
        const auto [left,back]=point(i+1);
        const auto [right,far]=point(i);
        trim.quad(left,right,right+h,left+h,tint);
        trim.quad(left+h,right+h,far+h,back+h,paint::cornice);
        trim.quad(far,back,back+h,far+h,paint::bitumen);
    }
    trim.closeOnly(first,a::coating_m);
}

// Ground floors sit at the measured street grade, independent of foundation
// depth. Use exactly the same openings in the massing and the close trim.
inline int count(const urban::Tier& tier, int i) {
    if (tier.low!=d::foundation_m || tier.skin!=urban::Skin::stone) return 0;
    const auto width=glm::length(tier.corner(i,false)-tier.corner(i+1,false));
    return int(std::round(width/a::post_span_m));
}

// Cut openings into the wall instead of placing lit windows on top of a
// second surface. Even the distant view has one depth at each pixel.
inline bool podium(Batch& stone, Batch& closed, Batch& lit,
                   const urban::Tier& tier, int i, vec3 tint) {
    const auto bays=count(tier,i);
    if (!bays) return false;
    const auto& lot=tier.building.lot;
    const auto bottom=tier.corner(i+1,false), end=tier.corner(i,false);
    const auto edge=end-bottom;
    const auto sill=bottom+up*(lot.ground+a::sill_m-tier.low);
    const auto top=bottom+up*(lot.ground+a::soffit_m-tier.low);
    stone.quad(bottom,end,sill+edge,sill,tint*d::skirt_shade);
    stone.quad(top,top+edge,tier.corner(i,true),tier.corner(i+1,true),tint*d::skirt_shade);
    const auto lite=top-sill;
    const auto step=glm::length(edge)/float(bays);
    const auto tiles=std::max(1.f,std::round(step/city_windows::bay_m));
    const auto floors=std::max(1.f,std::round(glm::length(lite)/city_windows::floor_m));
    auto from=sill;
    for (int j=0;j<bays;++j) {
        const auto to=sill+edge*(float(j+1)/float(bays));
        const auto open=noise(int(lot.center.x)+j,int(lot.center.y)+i)+.5f<a::open_chance;
        // Emission is a material property. Closed bays share the upper
        // stories' glazing so only occupied rooms shine in the dusk.
        auto& glass=open ? lit : closed;
        const auto v=glass.next();
        glass.quad(from,to,to+lite,from+lite,open?a::warm:a::blue);
        for (unsigned k=0;k<4;++k) {
            const vec2 uv((k==1||k==2?tiles:0.f)+float(j),(k>=2?floors:0.f)+float(i));
            glass.mesh.vertices[v+k].uv=uv/vec2(city_windows::panes,city_windows::rows);
        }
        from=to;
    }
    return true;
}

inline void lobby(Layered& trim, const urban::Tier& tier, vec3 tint) {
    for (int i=0;i<tier.sides();++i) {
        const auto bays=count(tier,i);
        if (!bays) continue;
        const auto start=tier.corner(i+1,false)+up*(tier.building.lot.ground-tier.low);
        const auto edge=tier.corner(i,false)-tier.corner(i+1,false);
        const auto along=glm::normalize(edge);
        const auto out=glm::cross(along,up);
        const auto step=glm::length(edge)/float(bays);
        const auto sill=start+up*a::sill_m;
        const auto top=start+up*a::soffit_m;
        const auto first=trim.mark();
        const auto frame=[&](vec3 p,vec3 q,vec3 h,vec3 color) {
            trim.quad(p,q,q+h,p+h,color);
        };
        for (int j=0;j<bays;++j) {
            const auto offset=along*(step*(float(j)+.5f));
            const auto door=sill+offset+out*(a::reveal_m+a::frame_m);
            const auto trimWidth=along*(a::frame_m*.5f);
            frame(door-trimWidth,door+trimWidth,up*a::transom_m,paint::metal);
        }
        const auto rail=sill+up*a::transom_m+out*(a::reveal_m+a::frame_m);
        frame(rail,rail+edge,up*a::frame_m,paint::metal);
        trim.closeOnly(first,a::reveal_m+a::frame_m);

        const auto columns=trim.mark();
        for (int j=0;j<=bays;++j) {
            const auto axis=start+along*(float(j)*step);
            const auto left=axis-along*(j?a::post_width_m*.5f:0.f);
            const auto right=axis+along*(j==bays?0.f:a::post_width_m*.5f);
            const auto near=out*a::post_depth_m;
            frame(left,left+near,up*a::soffit_m,tint);
            frame(left+near,right+near,up*a::soffit_m,tint);
            frame(right+near,right,up*a::soffit_m,tint);
        }
        const auto reveal=top+up*a::lintel_m+out*a::reveal_m;
        frame(reveal,reveal+edge,up*a::lintel_m,paint::grille);
        trim.omitDistant(columns,a::post_depth_m);

        const auto cover=trim.mark();
        const auto front=out*a::canopy_m;
        const auto roof=up*a::canopy_depth_m;
        const auto left=top+front, right=left+edge;
        frame(top,left,roof,paint::metal);
        frame(left,right,roof,paint::cornice);
        frame(right,top+edge,roof,paint::metal);
        frame(left+roof,right+roof,-front,paint::metal);
        frame(top,top+edge,front,paint::bitumen);
        trim.omitDistant(cover,a::canopy_m);
    }
}
} // namespace world::detail::streetfront
