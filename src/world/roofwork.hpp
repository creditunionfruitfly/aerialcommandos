#pragma once
#include "levels.hpp"
#include "arcade.hpp"
#include "city_paint.hpp"
#include "district.hpp"
#include "roof_plant.hpp"
#include "skyline.hpp"

namespace world::detail::roofwork {
namespace c = city_paint;
namespace d = district;
namespace f = roof_plant;
static_assert(f::fan_rim_m<d::grille_m && d::intake_m*2.f<std::min(d::vent_m.x,d::vent_m.z));
static_assert(d::vent_m.x<d::vent_pitch_m && f::stub_m>f::blade_height_m);

inline void rotor(Layered& trim, vec3 center) {
    trim.spindle(center-up*d::sunshade_m,center,d::intake_m,d::grille_m,c::grille,int(f::rotor_sides),true);
    const auto detail=trim.mark();
    const auto point=[&](float blade,float radius,float rise) {
        return center+horizontal(circle(turn*blade/f::blades)*radius,rise);
    };
    for (int i=0;i<int(f::blades);++i) {
        const auto t=float(i)+f::rotor_shift;
        const auto right=t+f::sweep;
        trim.quad(point(t,f::stub_m,f::blade_height_m),
                  point(right,f::stub_m,f::grate_m),
                  point(right+f::sweep,f::fan_rim_m,f::grate_m),
                  point(t+f::sweep,f::fan_rim_m,f::blade_height_m),f::blade_color);
    }
    trim.rod(center,center+up*f::stub_m,f::stub_m,f::stub_m,c::metal,int(f::hub_sides),true);
    trim.closeOnly(detail,f::stub_m);
}

inline void housing(Layered& metal, vec3 shift, vec3 size, vec3 tint) {
    metal.box(shift+up*(size.y*.5f),size,tint);
    const auto first=metal.mark();
    const auto height=size.y+f::shade_m*.5f;
    const auto strip=std::min(size.z*f::capping,size.z-f::shade_m);
    metal.box(shift+up*height,{size.x+f::shade_m,f::shade_m,strip},c::bitumen);
    const auto foot=shift+vec3(0,f::rib_m,size.z*.5f+f::rib_m);
    const auto x=vec3(f::hatch_m*.5f,0,0);
    const auto y=up*(size.y-f::rib_m*2.f);
    metal.quad(foot-x,foot+x,foot+x+y,foot-x+y,c::grille);
    const auto louver=vec3(f::inspection_m,0,0);
    for (float sign : {-1.f,1.f}) {
        const auto base=foot+vec3(sign*size.x*.25f,size.y*.5f,0);
        const auto step=up*f::inspection_m;
        metal.quad(base-louver,base+louver,base+louver+step,base-louver+step,c::bitumen);
        const auto top=base+step;
        const auto hood=vec3(0,-f::rib_m,f::shade_m);
        metal.quad(top-louver+hood,top+louver+hood,top+louver,top-louver,c::metal);
    }
    metal.closeOnly(first,f::shade_m+f::rib_m);
}

// Choose the opposite side of the access room for the condensers and reserve
// clearance inside the parapet, including when the last tier steps back.
inline void fit(Layered& metal, Layered& trim, const urban::Tier& tier, Random& random) {
    const auto& b=tier.building;
    if (tier.skin==urban::Skin::copper || b.lot.form==urban::Form::crown || b.lot.form==urban::Form::step)
        return;
    if (b.lot.form==urban::Form::block && b.lot.height<d::low_m.x) return;
    const auto startMetal=metal.next();
    const auto startTrim=trim.next();
    const auto shade=1.f-d::detail_variation*random.unit();
    const auto mount=b.lot.form==urban::Form::block ? d::skylight_m : d::roof_room_m;
    const auto limit=tier.cap-arcade::cap_m;
    const auto space=limit-vec2(mount.x,mount.z)*.5f-f::shade_m-f::rib_m;
    if (space.x<=0 || space.y<=0) return;
    const auto room=glm::min(space,tier.cap*d::house_shift);
    const vec3 shift(random.range(-1,1)*room.x,0,random.range(-1,1)*room.y);
    housing(metal,shift,mount,c::metal*shade);
    const auto pitch=d::vent_pitch_m;
    const auto end=int(random.unit()*(d::vent_rows+1));
    const auto count=std::min(end,int((limit.x-std::abs(shift.x))*2.f/pitch));
    const auto gap=(mount.z+d::vent_m.z)*.5f+d::sunshade_m;
    const auto z=shift.z+(shift.z>0 ? -gap : gap);
    if (std::abs(z)+d::vent_m.z*.5f<=limit.y) {
        for (int i=0;i<count;++i) {
            const auto x=(float(i)-.5f*float(count-1))*pitch;
            const vec3 foot(x+shift.x,0,z);
            metal.box(foot+up*(d::vent_m.y*.5f),d::vent_m,c::metal);
            rotor(trim,foot+up*(d::vent_m.y+d::sunshade_m));
            const auto sign=shift.z>0 ? 1.f : -1.f;
            const auto from=foot+vec3(0,d::sunshade_m,sign*d::vent_m.z*.5f);
            trim.rod(from,from+vec3(0,0,sign*d::sunshade_m),f::rib_m,f::rib_m,c::metal,4);
        }
    }
    const auto axis=[&](vec3 v) {
        return vec3(b.right.x*v.x+b.along.x*v.z,v.y,b.right.y*v.x+b.along.y*v.z);
    };
    const auto place=[&](Batch& batch,std::uint32_t start) {
        for (auto i=start;i<batch.next();++i) {
            auto& v=batch.mesh.vertices[i];
            v.position=axis(v.position)+b.at(vec2(0.f),b.roof());
            v.normal=axis(v.normal);
            v.tangent={axis(vec3(v.tangent)),v.tangent.w};
        }
    };
    place(metal,startMetal);
    place(trim,startTrim);
}
} // namespace world::detail::roofwork
