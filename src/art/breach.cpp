#include "breach.hpp"
#include "formation.hpp"
#include "breach_art.hpp"
#include "pressure_data.hpp"
#include "sea_settings.hpp"
#include "spray_settings.hpp"
#include "world/detail.hpp"
#include <algorithm>
#include <array>

namespace art {
namespace {
using engine::render::MeshBuilder,engine::render::Scene;
using engine::stage::Stage;
using world::detail::Batch,world::detail::Random,world::detail::circle;
using world::detail::turn,world::detail::up,world::detail::horizontal;
using glm::mat4,glm::vec2,glm::vec3,glm::vec4;
namespace b=breach_art;
namespace route=sim::campaign;

Scene submerged(Batch& batch) {
    // A solid light below the wave trough lets the sea refract and absorb it.
    MeshBuilder builder;
    batch.submit(builder,{.name="Sonar",.unlit=true});
    return builder.finish();
}

void vertex(Batch& batch,vec3 position,vec3 colour) {
    batch.mesh.vertices.push_back({position,up,{},{1,0,0,1},{colour,1}});
}

Scene returnRing() {
    Batch batch;
    constexpr auto n=unsigned(b::halo_segments);
    for(unsigned i=0;i<n;++i) {
        const auto radial=horizontal(circle(turn*float(i)/n));
        const auto p=batch.next(),next=((i+1)%n)*5;
        vertex(batch,(b::halo_m-b::halo_width_m)*radial,b::deep);
        vertex(batch,b::halo_m*radial,b::glow);
        vertex(batch,(b::halo_m+b::halo_width_m)*radial,b::aqua);
        vertex(batch,b::dash_m*radial,b::aqua);
        vertex(batch,(b::dash_m+b::dash_width_m)*radial,b::glow);
        const auto connect=[&](unsigned j) {
            batch.face(p+j,next+j,p+j+1);
            batch.face(next+j,next+j+1,p+j+1);
        };
        connect(0);
        connect(1);
        if(i%unsigned(b::group)>=unsigned(b::gap))connect(3);
    }
    return submerged(batch);
}

Scene airTrail() {
    Batch batch;
    Random random{std::uint32_t(b::seed)};
    for(int i=0;i<int(b::patches);++i) {
        const auto t=float(i)/(b::patches-1);
        const vec3 center{b::trail_bend_m*std::sin(turn*t),0,std::lerp(b::trail_start_m,b::trail_end_m,t)};
        // The surface shader supplies distortion. Keep the centers bright and
        // fall away to green over the rim of each little patch of trapped air.
        struct Patch { vec3 center; float radius; };
        std::array<Patch,std::size_t(b::drops)> patches{};
        auto* last=patches.data();
        for(int j=0;j<int(b::drops);++j) {
            const auto r=random.range(b::small_m,b::large_m);
            vec3 p{};
            int attempts=int(b::drops);
            do {
                const auto radial=horizontal(circle(random.unit()*turn));
                p=center+radial*random.unit()*b::patch_m;
                if(std::none_of(patches.data(),last,[&](const Patch& previous) {
                       return glm::distance(p,previous.center)<=r+previous.radius;
                   }))break;
            } while(--attempts);
            if(!attempts)continue;
            *last++={p,r};
            const auto index=batch.next();
            vertex(batch,p,b::air);
            for(unsigned k=0;k<unsigned(b::facets);++k) {
                const auto radial=horizontal(circle(turn*float(k)/b::facets));
                vertex(batch,p+r*radial,glm::mix(b::aqua,b::glow,random.unit()));
                batch.face(index,index+1+(k+1)%unsigned(b::facets),index+1+k);
            }
        }
    }
    return submerged(batch);
}

// The same gravity and waterline clipping as world spray. The world system
// supplies the center splashes. These low curtains roll off the sides.
void droplet(Batch& batch,vec3 center,vec2 axis,vec2 launch,float radius) {
    const auto along=glm::normalize(horizontal(axis*launch.x,launch.y));
    const auto across=horizontal({-axis.y,axis.x});
    const auto round=glm::cross(along,across);
    const auto start=batch.next();
    for(auto n:{along,-along,across,round,-across,-round}) {
        const bool end=std::abs(glm::dot(n,along))>spray_settings::lower;
        const auto v=center+n*(end?spray_settings::drop_axis:1.f)*radius;
        batch.mesh.vertices.push_back({v,n,launch,{end?across:along,1},{axis*.5f+.5f,1,1}});
    }
    for(unsigned i=0;i<4;++i) {
        const auto a=start+2+i,d=start+2+(i+1)%4;
        batch.face(start,a,d);
        batch.face(start+1,d,a);
    }
}

Scene sideSpray() {
    constexpr auto& course=route::plan(route::submarine);
    constexpr auto radius=course.beats.back().wave.front().radius;
    Batch batch;
    Random random{std::uint32_t(b::seed)};
    for(int chamber=-1;chamber<=1;++chamber)for(float side:{-1.f,1.f}) {
        const vec3 pivot{0,0,float(chamber)*2*radius*pressure_data::chamber_spacing};
        auto previous=batch.next();
        for(int i=0;i<=int(b::spray_steps);++i) {
            const auto angle=std::lerp(-b::spray_arc_rad,b::spray_arc_rad,float(i)/b::spray_steps);
            const auto axis=vec2(std::cos(angle)*side,std::sin(angle));
            const auto start=pivot+horizontal(axis)*(b::sheet_radius*radius);
            const auto skew=vec4(-axis.y,0,axis.x,1);
            const auto normal=glm::normalize(horizontal(axis,b::roll));
            const auto color=vec4(axis*.5f+.5f,0,1);
            const float flare=random.range(spray_settings::lower,1)*b::outflow_mps;
            const float lift=random.range(spray_settings::lower,1)*b::rise_mps;
            const auto at=batch.next();
            batch.mesh.vertices.push_back({start+up*b::sheet_depth_m,normal,{0,0},skew,color});
            batch.mesh.vertices.push_back({start,normal,{flare,lift},skew,color});
            if(i>0) {
                batch.face(previous,previous+1,at);
                batch.face(previous+1,at+1,at);
            }
            previous=at;
            for(int k=0;k<int(b::droplets);++k) {
                const vec2 speed{random.range(flare,b::outflow_mps),random.range(lift,b::mist_mps)};
                droplet(batch,start,axis,speed,random.range(b::thin_m,b::thick_m));
            }
        }
    }
    MeshBuilder builder;
    batch.submit(builder,{.name="Shoulder spray",.base={b::salt,1},.roughness=spray_settings::roughness,
                          .cutoff=.5f,.doubleSided=true,.shader=int(sea_settings::shader_slot),
                          .parameters={0,1,0,-1},.displacement=spray_settings::max_displacement_m});
    return builder.finish();
}
} // namespace

void Breach::prepare(Stage& stage) {
    if(stage.alive(echo.id))return;
    const auto make=[&](Prop& prop,Scene scene,const char* name) {
        prop.id=stage.spawn(stage.load(std::move(scene),name));
        (void)stage.show(prop.id,false);
    };
    make(echo,returnRing(),"Submerged echo");
    make(bubbles,airTrail(),"Air trail");
    make(curtain,sideSpray(),"Peel spray");
}

void Breach::hide(Stage& stage) {
    echo.hide(stage);
    bubbles.hide(stage);
    curtain.hide(stage);
}

void Breach::place(Stage& stage,const sim::Encounter& f,vec3 origin,float lag) {
    const bool boss=route::boss(f);
    const auto& sub=f.vessels[2];
    if(f.mission!=route::submarine || !(route::survey(f)||boss) ||
       (boss&&(!formation::visible(sub)||sub.flat))) {
        hide(stage);
        return;
    }
    prepare(stage);
    // The sonar sweep marks an unseen contact. Hand off to the hull and
    // the sheet of spray on the first frame of the reveal.
    if(!boss) {
        const float t=float(f.ticks)*sim::tick-lag;
        auto center=route::plan(f.mission).anchor-origin;
        center.y=-origin.y-b::depth_m;
        const auto water=glm::translate(mat4(1),center);
        echo.pose(stage,glm::rotate(water,t*turn*b::sweep_hz,up));
        const auto pulse=std::lerp(b::ambient,b::peak,.5f+.5f*std::sin(turn*t*b::glow_hz));
        (void)stage.glow(echo.id,b::glow*pulse);
        bubbles.pose(stage,water);
        curtain.hide(stage);
        return;
    }
    echo.hide(stage);
    bubbles.hide(stage);
    if(f.reveal>b::spray_start&&f.reveal<1) {
        auto center=sub.position-sub.velocity*lag;
        const float age=b::jet_duration_s*(f.reveal-b::spray_start)/(1-b::spray_start);
        center.y=-origin.y;
        curtain.pose(stage,glm::rotate(glm::translate(mat4(1),center),-sub.heading,up));
        (void)stage.parameters(curtain.id,vec4(age,1,center.y,-1));
    } else curtain.hide(stage);
}
} // namespace art
