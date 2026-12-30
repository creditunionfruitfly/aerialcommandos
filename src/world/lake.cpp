#include "detail.hpp"
#include "avenues.hpp"
#include "bank.hpp"
#include "lakeside.hpp"
#include "park.hpp"
#include "sea_settings.hpp"
#include "ground_palette.hpp"

namespace world::detail {
namespace {
namespace s = eola_site;
namespace g = eola_garden;
namespace w = sea_settings;
namespace p = lake_walk;
constexpr unsigned sectors = unsigned(s::rim_steps);

float angle(unsigned station) { return turn*float(station)/s::rim_steps; }

void ring(Batch& batch, unsigned first) {
    for (unsigned j=0; j<sectors; ++j) {
        const auto a = first+j, b=first+(j+1)%sectors;
        if (first==1) batch.face(0,b,a);
        else {
            batch.face(a-sectors,b-sectors,a);
            batch.face(a,b-sectors,b);
        }
    }
}

// Keep the basin and the raised edge in one connected mesh. The statewide
// grid dips underneath the walk and rises back through the outermost ring.
void basin(Batch& bank) {
    const auto vertex = [&](vec2 xz, float y, vec3 color) {
        bank.mesh.vertices.push_back({horizontal(xz,y),up,xz/g::turf_m,{1,0,0,-1},{color,1}});
    };
    vertex(vec2(0.f),-s::depth_m,g::bed);
    for (int i=1; i<=int(s::bed_rings); ++i) {
        const auto first = bank.next();
        for (unsigned j=0; j<sectors; ++j) {
            const float u = float(i)/s::bed_rings;
            const auto a = angle(j), r = eola::shore(a);
            vertex(circle(a)*(r*u),eola::profile(r*(u-1)),glm::mix(g::bed,g::mud,u*u));
        }
        ring(bank,first);
    }
    const auto dry = [&](float d, float drop=0.f) {
        const auto first=bank.next();
        for (unsigned j=0; j<sectors; ++j) {
            const auto a = angle(j);
            const auto p = circle(a)*(eola::shore(a)+d);
            const auto blade = detail::bank::field(p/g::turf_m);
            auto lawn = glm::mix(g::grass,g::dry,.5f+blade);
            if (d<s::edge_m) lawn=glm::mix(g::mud,g::moss,d/s::edge_m);
            const auto edge = d+g::edge_wander_m*detail::bank::field(p/s::reserve_m);
            lawn=glm::mix(lawn,ground_palette::built,glm::smoothstep(g::edge_first_m,g::edge_last_m,edge));
            float shade = 0;
            if (d<=s::reserve_m) {
                for (const auto& tree : eola::trees().trees) {
                    const auto ray = xz(tree.base)-p;
                    const float width = tree.radius*canopy::occlusion_spread;
                    shade=std::max(shade,1-glm::dot(ray,ray)/(width*width));
                }
            }
            const auto tint = lawn*((1-canopy::occlusion_strength*shade)*(1+g::grain*blade));
            vertex(p,eola::profile(d)-drop,tint);
        }
        ring(bank,first);
    };
    for (const auto d : {g::vine_m,s::edge_m,g::inner_m,s::walk_m,g::outer_m,s::reserve_m}) dry(d);
    dry(g::edge_last_m);
    dry(s::merge_m);
    dry(s::end_m,s::crossfall_m);
    // Smooth normals over neighboring rings without changing their UVs.
    const unsigned last=bank.next()-sectors;
    for (unsigned i=1; i<last; i+=sectors) {
        for (unsigned j=0; j<sectors; ++j) {
            const auto p = [&](unsigned id) {return bank.mesh.vertices[id].position;};
            const auto forward = p(i+(j+1)%sectors)-p(i+(j+sectors-1)%sectors);
            const auto outward = p(i+j+sectors)-p(i==1?0:i+j-sectors);
            auto& v = bank.mesh.vertices[i+j];
            v.normal = glm::normalize(glm::cross(forward,outward));
            const vec3 axis(1,0,0);
            v.tangent = {glm::normalize(axis-v.normal*v.normal.x),-1};
        }
    }
}

void promenade(Layered& walk, Layered& timber, Layered& iron) {
    walk.repeat=g::paving_m;
    timber.repeat=bath_paint::grain_m;
    iron.repeat=p::iron_repeat_m;
    const auto quay=glm::radians(s::quay_deg);
    const auto entrance=unsigned(std::floor(quay/turn*s::rim_steps));
    for (unsigned i=0; i<sectors; ++i) {
        const auto point = [](unsigned j,float d) {
            const auto a=angle(j%sectors);
            const float rise = std::abs(d-s::walk_m)>s::walk_width_m*.5f ? -s::path_rise_m : s::path_rise_m;
            return horizontal(circle(a)*(eola::shore(a)+d),eola::profile(d)+rise);
        };
        const auto band = [&](float d0,float d1,vec3 tint) {
            walk.quad(point(i,d0),point(i+1,d0),point(i+1,d1),point(i,d1),tint);
        };
        const auto low = s::walk_m-s::walk_width_m*.5f;
        const auto high = low+s::walk_width_m;
        if (i==entrance) {
            const auto land=circle(quay);
            const auto edge=horizontal(vec2(-land.y,land.x))*(s::quay_width_m*.5f);
            const auto heel=horizontal(land*(eola::shore(quay)+s::edge_m*p::splice),s::quay_rise_m);
            const auto join=horizontal(land*(eola::shore(quay)+s::edge_m),eola::profile(s::edge_m)+s::path_rise_m);
            walk.quad(heel-edge,heel+edge,join+edge,join-edge,g::curb);
            walk.quad(join-edge,join+edge,point(i+1,low),point(i,low),g::walk);
        } else band(low-s::verge_m,low,g::gravel);
        band(low,high,g::walk*(1+noise(int(i),0)*g::grain));
        band(high,high+s::verge_m,g::curb);
    }

    std::vector<vec3> installed;
    eola::landing([&](vec3 from,vec3 to,float width) {
        const auto axis=glm::normalize(to-from);
        const auto side=glm::cross(axis,up)*(width*.5f);
        const auto end=to-from;
        const auto count=int(std::ceil(glm::length(end)/s::plank_m));
        for (int i=0; i<count; ++i) {
            const auto a=from+end*(float(i)/float(count));
            const auto b=from+end*(float(i+1)/float(count));
            const auto tint=g::landing*(1+noise(i,count)*g::plank_grain);
            // The landing boards run from one edge of the pier to the other.
            timber.quad(a-side,a+side,b+side,b-side,tint);
        }
        const auto down=up*s::quay_depth_m;
        timber.quad(from-side-down,to-side-down,to+side-down,from+side-down,g::post);
        timber.quad(from+side,from-side,from-side-down,from+side-down,g::post);
        timber.quad(to-side,to+side,to+side-down,to-side-down,g::post);
        for (float sign : {-1.f,1.f}) {
            const auto a=from+side*sign,b=to+side*sign;
            if (sign>0) timber.quad(b,a,a-down,b-down,g::post);
            else timber.quad(a,b,b-down,a-down,g::post);
            for (const auto p : {a,b}) {
                const auto post = horizontal(xz(p));
                if (std::ranges::any_of(installed,[&](vec3 q) {return glm::distance(q,post)<2*s::post_m;})) continue;
                installed.push_back(post);
                const auto cap=post+up*s::post_height_m;
                timber.spindle(post-up*s::overlap_m,cap,s::post_m,s::post_m,g::post,int(s::post_sides),true);
                const auto first=iron.mark();
                iron.rod(cap-up*p::cap_height_m,cap+up*p::cage_m,
                         s::post_m+p::cage_m,s::post_m,p::trim,int(s::post_sides),true);
                iron.closeOnly(first,p::cap_height_m);
            }
        }
    });
}

void water(Batch& lake) {
    const auto vertex=[&](vec2 at) {
        lake.mesh.vertices.push_back({horizontal(at),up,at,{1,0,0,-1},{1,1,1,1}});
    };
    vertex(vec2(0.f));
    for (unsigned i=0; i<sectors; ++i) {
        const float a=angle(i);
        vertex(circle(a)*(eola::shore(a)+s::overlap_m));
    }
    ring(lake,1);
}
} // namespace

Scene eolaPark() {
    Layered bank,walk,timber,iron,lights,lake,courts;
    basin(bank);
    promenade(walk,timber,iron);
    lakeside::seats(iron,lights,timber);
    water(lake);
    Levels levels;
    auto& b=levels.mesh;
    avenues::draw(levels);
    courts.repeat=g::paving_m;
    avenues::courts(courts);
    levels.add(bank,{.name="Eola lawns and bed"},aggregate(b,unsigned(g::pixels),false));
    const auto paving=b.material({.name="Lakeside path"},lakeside::pavers(b));
    levels.add(courts,paving);
    levels.add(walk,paving);
    levels.add(timber,{.name="Western landing"},bathFinish(b,true));
    const auto enamel=lakeside::enamel(b);
    levels.add(iron,{.name="Lakeside ironwork",.metallic=p::finish},enamel);
    levels.add(lights,{.name="Walkway lights",.emissive=p::glow,.roughness=p::sparkle},enamel);
    levels.add(lake,{.name="Eola water",.base={sea::region::sea_lake.deep,1},
               .roughness=coasts::still_roughness,.blend=true,.shader=int(w::shader_slot),
               .lobes={.ior=sea::region::sea_medium_ior}});
    return levels.finish();
}
} // namespace world::detail
