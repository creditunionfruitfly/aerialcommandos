#pragma once
#include "bath_finish.hpp"
#include "eola.hpp"
#include "eola_garden.hpp"
#include "grain.hpp"
#include "lake_walk.hpp"
#include "levels.hpp"

namespace world::detail::lakeside {
namespace p = lake_walk;
namespace s = eola_site;
namespace g = eola_garden;
static_assert(unsigned(s::rim_steps)%unsigned(p::posts_every)==0);
static_assert(unsigned(s::rim_steps)%unsigned(p::seat_every)==0);
static_assert(p::furniture_m>s::walk_m+s::walk_width_m*.5f+s::verge_m);
static_assert(p::furniture_m<g::outer_m && p::water_max_m<g::vine_m);

inline MeshBuilder::Maps pavers(MeshBuilder& mesh) {
    return grain(mesh,"Offset pavers",unsigned(g::pixels),p::paving_depth,[](vec2 uv,float grit) {
        auto grid=uv*vec2(p::paver_x,p::paver_y);
        grid.x+=.5f*float(int(grid.y)%2);
        const auto local=glm::abs(glm::fract(grid)-.5f);
        const auto t=glm::smoothstep(0.f,p::width,.5f-std::max(local.x,local.y));
        const auto slab=noise(int(grid.x)%int(p::paver_x),int(grid.y));
        const auto shade=1.f+p::vein*slab+p::patch*periodic(uv,int(p::paver_cells))+p::grain*grit;
        const auto tone=std::lerp(p::joint,shade,t);
        return Texel{vec3(tone),tone,std::lerp(p::joint,1.f,t),p::roughness+p::patch*grit};
    });
}

inline MeshBuilder::Maps enamel(MeshBuilder& mesh) {
    return grain(mesh,"Fired finish",unsigned(p::skin_pixels),p::grain_depth,[](vec2 uv,float grit) {
        const auto glint=p::grain*(grit+periodic(uv,int(p::paver_cells)));
        return Texel{vec3(1.f-p::grain+glint),glint,1,p::enamel-glint,1};
    });
}

// The metal and glass share the same profile. Only the smaller collars,
// rods and terminal disappear independently. These lamps add no draw lights.
inline void lantern(Layered& iron, Layered& glass, vec3 base) {
    constexpr auto sides=int(s::post_sides);
    const auto foot=base+up*p::base_m;
    const auto stem=base+up*p::shaft_m;
    const auto shade=stem+up*p::socket_m;
    const auto cap=shade+up*p::bulb_m;
    const auto crown=cap+up*p::rise_m;
    iron.spindle(base-up*p::plinth_m,foot,p::foot_m,p::heel_m,p::iron,sides,true);
    iron.spindle(foot,stem,p::stem_m,p::tip_m,p::iron,sides);
    iron.spindle(stem,shade,p::stem_m,p::socket_m,p::iron,sides);
    glass.spindle(shade,cap,p::socket_m,p::glass_m,p::glass,sides);
    iron.spindle(cap,crown,p::cap_m,p::tip_m,p::iron,sides,true);
    const auto fine=iron.mark();
    iron.rod(foot,foot+up*p::collar_m,p::heel_m,p::stem_m,p::trim,sides);
    iron.rod(crown,crown+up*p::finial_m,p::tip_m,p::cage_m,p::trim,sides,true);
    for (int i=0;i<int(p::wedges);++i) {
        const auto axis=horizontal(circle(turn*float(i)/p::wedges));
        iron.rod(shade+axis*p::socket_m,cap+axis*p::glass_m,p::cage_m,p::cage_m,p::iron,4);
    }
    iron.closeOnly(fine,p::finial_m);
}

inline void bench(Layered& boards, vec3 base, vec3 towardLake) {
    const auto first=boards.mark();
    const auto start=boards.next();
    const auto seat=p::seat_m-p::board_m*.5f;
    const auto half=p::pitch_m*(p::slats-1.f)*.5f;
    const auto rear=half+p::slat_m*.5f+p::leg_m*.5f;
    const auto foot=-p::plinth_m;
    for (float sign : {-1.f,1.f}) {
        const auto x=sign*p::leg_slot_m;
        const auto leg=[&](float z,float end) {
            boards.box({x,(end+foot)*.5f,z},{p::leg_m,end-foot,p::leg_m},g::post);
        };
        leg(half,seat-p::leg_m);
        leg(-rear,p::back_m);
        boards.box({x,seat-p::leg_m*.5f,0},{p::leg_m,p::leg_m,half*2.f+p::slat_m},g::post);
    }
    for (int j=0;j<int(p::slats);++j) {
        const auto z=float(j)*p::pitch_m-half;
        boards.box({0,p::seat_m,z},{p::seat_length_m,p::board_m,p::slat_m},g::landing);
    }
    for (float y=p::back_m-p::slat_m*.5f;y>p::seat_m+p::slat_m*.5f;y-=p::pitch_m)
        boards.box({0,y,-rear+(p::leg_m+p::board_m)*.5f},{p::seat_length_m,p::slat_m,p::board_m},g::landing);
    const auto across=glm::cross(up,towardLake);
    const auto orient=[&](vec3 v){ return across*v.x+up*v.y+towardLake*v.z; };
    for (auto i=start;i<boards.next();++i) {
        auto& v=boards.mesh.vertices[i];
        v.position=base+orient(v.position);
        v.normal=orient(v.normal);
        v.tangent={orient(vec3(v.tangent)),v.tangent.w};
    }
    boards.omitDistant(first,p::back_m+p::plinth_m);
}

inline void seats(Layered& iron, Layered& glass, Layered& boards) {
    iron.repeat=glass.repeat=p::iron_repeat_m;
    const auto gate=glm::radians(s::quay_deg);
    const auto land=circle(gate);
    const auto opening=land*(eola::shore(gate)+s::walk_m-s::walk_width_m);
    const auto edge=vec2(-land.y,land.x)*(s::quay_width_m*.5f+2.f*p::foot_m);
    for (const float side : {-1.f,1.f}) {
        const auto location=opening+edge*side;
        lantern(iron,glass,horizontal(location,eola::profile(eola::offset(location))));
    }
    for (unsigned i=0;i<unsigned(s::rim_steps);++i) {
        const float angle=turn*float(i)/s::rim_steps;
        if (std::abs(std::remainder(angle-gate,turn))<p::skip_rad) continue;
        const auto axis=circle(angle);
        const auto base=horizontal(axis*(eola::shore(angle)+p::furniture_m),eola::profile(p::furniture_m));
        if (!(i%unsigned(p::posts_every))) lantern(iron,glass,base);
        else if (i%unsigned(p::seat_every)==unsigned(p::seat_phase)) bench(boards,base,horizontal(-axis));
    }
}
} // namespace world::detail::lakeside
