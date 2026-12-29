#pragma once
#include "bank.hpp"
#include "central.hpp"
#include "eola.hpp"
#include "materials.hpp"
#include "street_paint.hpp"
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

inline MeshBuilder::Maps coverMap(MeshBuilder& b) {
    using namespace engine::render;
    Texture color{"City and gardens",extent,extent,std::bit_width(extent),Format::srgb8,{}};
    color.bytes.reserve(extent*extent*6);
    for (unsigned i=0;i<extent*extent;++i) {
        const auto tint=palette[(codes[i/4]>>(12-(i%4)*4))&15];
        const auto p=vec2(i%extent,i/extent)*m::spacing_m+corner;
        const auto edge=vec2(d::extent_east_m,d::extent_south_m)-glm::abs(p-center);
        const auto bias=d::edge_noise_m*bank::field(p/d::cloud_m);
        const auto w=glm::smoothstep(0.f,d::extent_soft_m,std::min(edge.x,edge.y)+bias);
        auto rgb=tint*(k::color_gain/255.f);
        if (w<1.f) {
            const auto site=atlas().sample(projected(horizontal(p)+eola::reference,fort()));
            rgb=glm::mix(glm::sqrt(site.tint),rgb,w);
        }
        color.bytes.insert(color.bytes.end(),{channel(rgb.x),channel(rgb.y),channel(rgb.z),255});
    }
    finishLevels(color);
    return {.albedo=b.texture(std::move(color))};
}

inline MeshBuilder::Maps lanes(MeshBuilder& b,bool divided) {
    using namespace engine::render;
    constexpr auto side=unsigned(k::pixels);
    Texture color{divided?"Divided road":"Local streets",side,side,std::bit_width(side),Format::srgb8,{}};
    color.bytes.reserve(side*side*6);
    for (unsigned j=0;j<side;++j) {
        for (unsigned i=0;i<side;++i) {
            const auto st=(vec2(i,j)+.5f)/float(side);
            const auto across=std::abs(st.x-.5f);
            vec3 rgb=divided?k::motorway:k::road;
            if (across>k::road_width) rgb=k::sidewalk;
            else if (across>k::road_width-k::marking) rgb=k::white;
            else if (divided && across<k::median) rgb=k::paint;
            else if (glm::fract(st.y*k::dashes)>k::break_fraction) {
                if (divided) {
                    const auto stripe=std::abs(std::remainder(across,k::road_width/k::lanes));
                    if (stripe<k::marking*.5f) rgb=k::white;
                } else if (across<k::marking) rgb=k::sand;
            }
            rgb=glm::sqrt(rgb*(1+noise(int(i),int(j))*k::grain));
            color.bytes.insert(color.bytes.end(),{channel(rgb.x),channel(rgb.y),channel(rgb.z),255});
        }
    }
    finishLevels(color);
    return {.albedo=b.texture(std::move(color))};
}

inline void district(Batch& ground) {
    constexpr auto width=extent/unsigned(m::mesh_step)+1;
    ground.mesh.vertices.reserve(width*width);
    ground.mesh.indices.reserve((width-1)*(width-1)*6);
    for (unsigned j=0;j<width;++j) {
        for (unsigned i=0;i<width;++i) {
            const auto pixel=vec2(i,j)*m::mesh_step;
            const auto at=corner+pixel*m::spacing_m;
            const auto uv=(pixel+.5f)/m::side;
            const auto shade=1.f-k::shade*(.5f+noise(int(i),int(j)));
            ground.mesh.vertices.push_back({horizontal(at,grade(at)),up,uv,{1,0,0,-1},{shade,shade,shade,1}});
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

inline void draw(MeshBuilder& builder) {
    Batch blocks,roads,divided;
    district(blocks);
    for (const auto road:traces) {
        const bool wide=road.width>d::street_m*k::frame;
        line(wide?divided:roads,road,d::artery_foot_m+(wide?d::artery_rise_m:0.f));
    }
    blocks.submit(builder,{.name="Urban cover",.roughness=k::base_rough},coverMap(builder));
    roads.submit(builder,{.name="Neighborhood lanes",.roughness=k::road_rough},lanes(builder,false));
    divided.submit(builder,{.name="Divided roads",.roughness=k::frame_rough},lanes(builder,true));
}
} // namespace world::detail::avenues
