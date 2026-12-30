#pragma once
#include "airfield.hpp"
#include "citrus_yard.hpp"
#include "cladding.hpp"
#include "levels.hpp"
#include "grain.hpp"
#include "structures.hpp"

namespace world::detail::field {
namespace a=airfield;
namespace c=cladding;
namespace s=structures;
namespace h=citrus_yard;
constexpr vec3 east{1,0,0},south{0,0,1};
static_assert(h::entry_m+h::window_m.y*.5f+h::reveal_m<h::sweep_m-h::margin_m-h::pin_m);

inline MeshBuilder::Maps glass(MeshBuilder& mesh) {
    return grain(mesh,"Coated panes",unsigned(h::pixels),h::optic_depth,[](vec2 uv,float grit) {
        const auto film=periodic(uv,int(h::frost_cells))*h::haze+grit*h::dust;
        const auto wash=glm::smoothstep(0.f,h::coating,std::abs(uv.x-.5f));
        const auto tint=h::glass_tone*(1.f-h::haze*wash+film);
        return Texel{tint,film,1.f,1.f-h::glass_power*wash+film,1.f};
    });
}

inline MeshBuilder::Maps cloth(MeshBuilder& mesh) {
    return grain(mesh,"Stitched canvas",unsigned(h::pixels),h::mesh_depth,[](vec2 uv,float grit) {
        const auto stitch=glm::min(uv,1.f-uv);
        const auto hem=glm::smoothstep(0.f,h::stitch,std::min(stitch.x,stitch.y));
        const auto weave=std::cos(turn*uv.x*h::threads)*std::sin(turn*uv.y*h::threads);
        const auto raised=h::weave*weave+h::dust*grit;
        const auto value=std::lerp(h::patch,1.f,hem);
        return Texel{vec3(value+raised),raised+1.f-hem,value,1.f-h::haze*hem};
    });
}

// Split each shutter into continuous painted courses. Keeping the same UV
// frame across the bends avoids both a decal depth offset and a seam in
// the corrugations. Orange end panels make the opening read on approach.
inline void shutter(Batch& panel,Layered& metal,Layered& panes,vec3 sill,float bay,float high,
                    int index,vec3 tint) {
    const auto depth=east*s::fascia_m;
    const auto front=sill-depth*.5f;
    const auto half=south*((bay-s::hangar_door_gap_m)*.5f);
    const auto left=front-half,right=front+half;
    const auto stripe=[](int i) {
        return std::lerp(h::sweep_m,h::tips_m,std::abs(float(i)*2.f/s::hangar_doors-1.f));
    };
    const auto y=vec2(stripe(index),stripe(index+1));
    auto bottom=vec2(0);
    const auto band=[&](vec2 top,vec3 paint) {
        const auto first=panel.next();
        panel.quad(left+up*bottom.x,right+up*bottom.y,right+up*top.y,left+up*top.x,paint);
        for (auto i=first;i<panel.next();++i) {
            auto& v=panel.mesh.vertices[i];
            v.uv=vec2(v.position.z,v.position.y)/panel.repeat;
            v.tangent={south,1};
        }
        bottom=top;
    };
    band(y-h::margin_m-h::pin_m,tint);
    band(y-h::margin_m,c::hoist);
    band(y,tint);
    band(y+h::band_m,a::white);
    band(vec2(high),tint);
    const auto top=up*high;
    panel.quad(left+depth,left,left+top,left+top+depth,a::rail);
    panel.quad(right,right+depth,right+top+depth,right+top,a::rail);

    // Twin windows and projecting rain hoods sit between the vertical
    // braces. The painted shutter under them stays intact at distance.
    const auto start=metal.mark(), glassStart=panes.mark();
    for (float sign : {-1.f,1.f}) {
        const auto at=front+up*h::entry_m+south*(sign*bay*.25f);
        const auto x=east*h::window_m.z;
        const auto z=south*(h::window_m.x*.5f);
        const auto rise=up*(h::window_m.y*.5f);
        const auto lower=at-x-rise;
        const auto upper=at-x+rise;
        panes.quad(lower-z,lower+z,upper+z,upper-z,h::sill_tint);
        for (float side : {-1.f,1.f}) {
            const auto post=at-x*.5f+(z+south*h::reveal_m*.5f)*side;
            metal.box(post,{h::window_m.z,h::window_m.y,h::reveal_m},a::rail);
        }
        const auto strip=vec3(h::window_m.z,h::reveal_m,h::window_m.x+2.f*h::reveal_m);
        metal.box(at-x*.5f-rise-up*(h::reveal_m*.5f),strip,a::rail);
        const auto hood=x+east*h::reveal_m+up*h::fastener_m;
        metal.quad(upper-z-east*h::reveal_m,upper+z-east*h::reveal_m,upper+z+hood,upper-z+hood,a::white);
        for (int k=1;k<int(h::window_spars);++k) {
            const auto off=(float(k)*2.f/h::window_spars-1.f)*z;
            metal.rod(lower+off,upper+off,h::fastener_m,h::fastener_m,a::white,4);
        }
    }
    metal.omitDistant(start,h::window_m.z+h::reveal_m);
    panes.omitDistant(glassStart,h::window_m.z);
}

inline void gable(Batch& walls, Layered& metal, vec3 end,float sign,float half) {
    const auto outward=east*sign;
    const auto tangent=-south*sign;
    const auto peak=end+up*s::barrack_roof_m;
    const auto l=end-tangent*half,r=end+tangent*half;
    const auto first=walls.next();
    for (const auto p : {l,r,peak}) {
        const vec2 uv=vec2(glm::dot(p,tangent),p.y)/walls.repeat;
        walls.mesh.vertices.push_back({p,outward,uv,{tangent,1},{a::paint,1}});
    }
    walls.face(first,first+1,first+2);
    const auto start=metal.mark();
    const auto lip=outward*s::gutter_m;
    for (const auto edge : {l,r}) {
        metal.rod(peak+lip,edge+lip,h::reveal_m,h::reveal_m,a::white,4);
        metal.rod(peak,edge,h::reveal_m,h::reveal_m,h::deck_tint,4);
    }
    for (int i=0;i<int(h::vents);++i) {
        const auto u=float(i)*h::vent_pitch_m;
        const auto point=end+up*(u+h::louver_m)+outward*h::louver_m;
        const auto width=tangent*(h::vent_width_m*(1.f-u/s::barrack_roof_m));
        const auto step=up*h::louver_m-outward*h::louver_m;
        metal.quad(point-width,point+width,point+width+step,point-width+step,a::rail);
    }
    metal.closeOnly(start,h::louver_m);
}

inline void service(Layered& metal,Layered& glass,vec3 threshold,float sign) {
    const auto outward=sign*east;
    const auto door=threshold+outward*(h::door_m.x*.5f)+up*(h::door_m.y*.5f);
    const auto pane=door+outward*(h::door_m.x*.5f)+up*h::door_light_m;
    const auto grip=door+outward*(h::door_m.x*.5f+h::handle_m)+south*h::door_light_m;
    const auto lintel=door+up*(h::door_m.y*.5f);
    const auto frame=metal.mark(),window=glass.mark();
    metal.box(door,h::door_m,h::deck_tint);
    metal.box(lintel,{h::casing_m*2,h::casing_m,h::door_m.z+h::casing_m},a::white);
    metal.rod(grip-up*h::cap_m,grip+up*h::cap_m,h::handle_m,h::handle_m,a::rail,6,true);
    glass.box(pane,{h::fastener_m,h::door_light_m,h::door_m.z*.5f},a::glass*h::optic_gain);
    metal.omitDistant(frame,h::door_m.x+h::casing_m);
    glass.omitDistant(window,h::door_m.x+h::fastener_m);
}

inline void window(Layered& metal,vec3 center,float sign) {
    const auto rise=up*(s::glass_height_m*.5f);
    const auto side=south*sign;
    const auto mid=center+side*(s::window_margin_m*.5f);
    const auto width=s::barrack_glass_m;
    const auto start=metal.mark();
    metal.box(mid-rise,{width,h::reveal_m,h::skirt_m},h::deck_tint);
    metal.box(mid+rise+side*h::reveal_m,{width+h::casing_m,h::reveal_m,h::skirt_m+h::casing_m},a::sage);
    for (float k : {-1.f,0.f,1.f}) {
        const auto at=mid+east*(k*width*.5f);
        metal.box(at,{h::fastener_m,s::glass_height_m,h::reveal_m},a::rail);
    }
    metal.omitDistant(start,h::skirt_m+h::casing_m);
}

// A shared circular section at each bend closes the joints between
// orange and cream fabric. The low mesh removes alternate radial samples.
inline void windsock(Layered& cloth,vec3 high) {
    constexpr unsigned sides=unsigned(s::sleeve_sides);
    static_assert(sides>=6 && sides%2==0);
    const auto axis=s::sleeve_wind*s::sleeve_length_m;
    const auto across=glm::normalize(glm::cross(axis,up));
    const auto start=cloth.mark();
    const auto first=cloth.next();
    const auto radiusChange=s::sleeve_radius_m*(s::sleeve_end-1.f);
    for (int j=0;j<int(s::sleeve_sections);++j) {
        for (int k : {0,1}) {
            const auto t=float(j+k)/s::sleeve_sections;
            const auto p=high+axis*t-up*(s::sleeve_drop_m*t*t);
            const auto tangent=axis-up*(2.f*s::sleeve_drop_m*t);
            const auto normal=glm::normalize(tangent);
            const auto along=glm::cross(normal,across);
            for (unsigned i=0;i<=sides;++i) {
                const auto u=float(i)/s::sleeve_sides;
                const auto cs=i==sides?vec2(1,0):circle(turn*u);
                const auto ray=across*cs.x+along*cs.y;
                const auto n=glm::normalize(ray-normal*(radiusChange/glm::length(tangent)));
                const vec4 dir{along*cs.x-across*cs.y,1};
                cloth.mesh.vertices.push_back({p+ray*(s::sleeve_radius_m+t*radiusChange),n,
                    {u,float(k)},dir,{j%2?a::paint:a::safety,1}});
            }
        }
    }
    const auto rings=[&](unsigned step,auto add) {
        for (unsigned row=0;row<unsigned(s::sleeve_sections);++row)
            for (unsigned i=0;i<sides;i+=step) {
                const auto a=first+2*row*(sides+1)+i,b=a+sides+1;
                add(a,a+step,b+step);
                add(a,b+step,b);
            }
    };
    rings(1,[&](auto i,auto j,auto k){cloth.face(i,j,k);});
    const auto error=s::sleeve_radius_m*(1.f-std::cos(turn/s::sleeve_sides));
    cloth.simplify(start,error,[&](auto add){rings(2,add);});
}
} // namespace world::detail::field
