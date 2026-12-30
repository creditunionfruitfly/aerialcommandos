#pragma once
#include "bank.hpp"
#include "lake_walk.hpp"
#include "levels.hpp"
#include "central.hpp"
#include "eola.hpp"
#include "district_cover.hpp"
#include "streets.hpp"
#include "terrain.hpp"
#include "skyline.hpp"
#include "urban_tint.hpp"

// Commercial ground around Lake Eola. One nibble per 10 m cell captures the
// distribution of foliage, shade and concrete. The roads are original strips
// traced in map coordinates. No traffic, real signs, names or imagery.
namespace world::detail::avenues {
namespace d = central;
namespace k = street_paint;
namespace m = urban_tint;

using urban::Road, urban::traces;
#include "orlando_surface.inc"
constexpr unsigned extent=unsigned(m::side);
constexpr vec2 corner{m::west_m,m::north_m};
constexpr vec2 center=corner+vec2(m::side*m::spacing_m*.5f);
static_assert(std::size(palette)==16 && std::size(codes)*4==extent*extent);
static_assert(std::has_single_bit(extent) && extent%unsigned(m::mesh_step)==0);

inline float margin(vec2 at) {
    return std::min(eola::cityEdge(at), eola::offset(at)-d::park_clear_m);
}

inline float grade(vec2 at) {
    const auto point=horizontal(at)+eola::reference;
    const float terrain=atlas().floor(projected(point,fort()));
    const auto distance=std::min(margin(at),terrain);
    const auto blend=glm::smoothstep(0.f,d::feather_m,distance);
    return terrain-eola_site::level_m+std::lerp(-d::edge_depth_m,d::road_surface_m,blend);
}

// Each mesh interval covers several 10 m survey cells. Integrate their
// intensities before interpolation to avoid skipping alternate city rows.
inline vec3 measured(unsigned x,unsigned z) {
    constexpr auto step=unsigned(m::mesh_step);
    vec3 tone(0);
    for (unsigned j=0;j<step;++j) {
        for (unsigned i=0;i<step;++i) {
            const auto cell=std::min(z+j,extent-1)*extent+std::min(x+i,extent-1);
            tone+=palette[(codes[cell/4]>>(12-(cell%4)*4))&15];
        }
    }
    return tone/(255.f*float(step*step));
}

inline void district(Batch& ground) {
    constexpr auto width=extent/unsigned(m::mesh_step)+1;
    ground.mesh.vertices.reserve(width*width);
    ground.mesh.indices.reserve((width-1)*(width-1)*6);
    for (unsigned j=0;j<width;++j) {
        for (unsigned i=0;i<width;++i) {
            const auto pixel=vec2(i,j)*m::mesh_step;
            const auto at=corner+pixel*m::spacing_m;
            const auto bias=d::edge_noise_m*bank::field(at/d::cloud_m);
            const auto inner=glm::smoothstep(0.f,d::extent_soft_m,eola::cityEdge(at)+bias);
            const auto shade=1.f-k::shade*(.5f+noise(int(i),int(j)));
            const auto location=projected(horizontal(at)+eola::reference,fort());
            const auto tone=measured(unsigned(pixel.x),unsigned(pixel.y));
            auto surface=cover::district(atlas().sample(location),location,tone,k::color_gain,inner,shade);
            if (eola::inlandWater(location)) surface.developed=0;
            ground.mesh.vertices.push_back({horizontal(at,grade(at)),up,surface.uv,{1,0,0,-1},
                                            {surface.tint,surface.developed}});
            if (!i || !j) continue;
            const auto a=(j-1)*width+i-1;
            ground.face(a,a+width,a+1);
            ground.face(a+1,a+width,a+width+1);
        }
    }
}

inline void line(Batch& pavement,Road route,float height) {
    const vec2 start(route.x0,route.z0), end(route.x1,route.z1);
    const auto length=glm::distance(start,end);
    const auto axis=(end-start)/length;
    const auto side=vec2(-axis.y,axis.x);
    const int steps=int(std::ceil(length/d::artery_pitch_m));
    for (int i=0;i<=steps;++i) {
        const float t=float(i)/float(steps);
        const auto next=pavement.next();
        for (float offset : {-.5f,.5f}) {
            const auto p=glm::mix(start,end,t)+side*(offset*route.width);
            const auto y=grade(p)+height;
            const auto uv=vec2(offset+.5f,t*length/d::artery_repeat_m);
            pavement.mesh.vertices.push_back({horizontal(p,y),up,uv,{horizontal(side),1},{1,1,1,1}});
        }
        if (i==0) continue;
        pavement.face(next-2,next-1,next);
        pavement.face(next,next-1,next+1);
    }
}

// Sample short sections of each plaza against the same grade as the roads.
// Carry the vertical return below the urban surface at every corner.
inline void courts(Batch& paving) {
    namespace p=lake_walk;
    constexpr std::array<vec2,5> corners{{{-1,1},{1,1},{1,-1},{-1,-1},{-1,1}}};
    for (const auto& site : urban::lakefront()) {
        const auto& lot=site.lot;
        const auto outer=lot.form==urban::Form::block ? p::court_margin_m : p::court_m;
        if (margin(lot.center)<glm::length(lot.size)*.5f+outer) continue;
        const auto span=lot.size*.5f+outer;
        for (unsigned j=1;j<corners.size();++j) {
            const auto from=corners[j-1],to=corners[j];
            const auto steps=unsigned(std::ceil(glm::length((to-from)*span)/d::artery_pitch_m));
            const auto at=[&](unsigned i,float offset) {
                const auto loc=glm::mix(from,to,float(i)/float(steps))*(lot.size*.5f+offset);
                auto point=site.at(loc,0);
                point.y=grade(xz(point))+p::curb_m;
                return point;
            };
            auto a=at(0,outer), b=at(0,-p::toe_m);
            for (unsigned i=1;i<=steps;++i) {
                const auto next=at(i,outer),inside=at(i,-p::toe_m);
                paving.quad(a,next,inside,b,p::plaza);
                paving.quad(a,a-up*p::toe_m,next-up*p::toe_m,next,p::plaza_edge);
                a=next;
                b=inside;
            }
        }
    }
}

inline void draw(Levels& levels) {
    Layered blocks,roads,divided;
    auto& builder=levels.mesh;
    district(blocks);
    for (const auto road:traces) {
        const bool wide=road.width>d::street_m*k::frame;
        line(wide?divided:roads,road,d::artery_foot_m+(wide?d::artery_rise_m:0.f));
    }
    levels.add(blocks,groundMaterial("Urban cover",k::base_rough),groundMaps(builder));
    levels.add(roads,{.name="Neighborhood lanes",.roughness=k::road_rough},street::lanes(builder,false));
    levels.add(divided,{.name="Divided roads",.roughness=k::frame_rough},street::lanes(builder,true));
}
} // namespace world::detail::avenues
