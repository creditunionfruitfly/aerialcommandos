#include "course.hpp"
#include "formation.hpp"
#include "course_art.hpp"
#include "world/detail.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace art {
namespace {
using engine::stage::Stage;
using engine::render::MeshBuilder,engine::render::Scene;
using world::detail::Batch,world::detail::turn;
using glm::vec3,glm::mat4;
namespace c=course_art;
namespace path=sim::campaign;

Scene light(Batch& batch,float opacity) {
    MeshBuilder builder;
    // Solid markers need to enter the depth pass. Transparent markers behind
    // the refractive surface pass vanished anywhere the Gulf lay beyond them.
    batch.submit(builder,{.name="Formation",.base={1,1,1,opacity},
                          .blend=opacity<1,.doubleSided=true,.unlit=true});
    return builder.finish();
}

// Three adjacent bands with shared edges. Never layer a bright decal over a
// coplanar outline at flight distances. The full scored opening stays clear.
void outline(Batch& batch,vec3 color,const auto& border) {
    constexpr std::array<float,4> stops{0,c::edge,1-c::edge,1};
    for(std::size_t i=1;i<stops.size();++i) {
        const auto a=border(stops[i-1]),b=border(stops[i]);
        for(std::size_t j=1;j<a.size();++j)
            batch.quad(a[j-1],a[j],b[j],b[j-1],i==2?color:c::ink);
    }
}

Scene gateLight(bool sonar) {
    Batch b;
    const auto line=sonar?c::sonar:c::aqua;
    for(float x:{-1.f,1.f})for(float y:{-1.f,1.f}) {
        const auto point=[&](float a,float h){return vec3(x*a,y*h,0);};
        outline(b,line,[&](float t) {
            const auto u=t*c::thickness_x,v=t*c::thickness_y;
            return std::array{
                point(c::corner_x,1+v),point(1-c::chamfer_x+u,1+v),
                point(1+u,1-c::chamfer_y+v),point(1+u,c::corner_y)};
        });
        outline(b,sonar?c::white:c::amber,[&](float t) {
            const auto mark=c::corner_x-c::space;
            return std::array{point(mark-c::tick,1+t*c::thickness_y),
                              point(mark,1+t*c::thickness_y)};
        });
    }
    if(sonar) {
        // Short dashes distinguish the sonar return without relying on green.
        for(int i=0;i<int(c::sonar_sections);++i) {
            const auto tip=[&](float phase,float band) {
                const auto angle=turn*(float(i)+phase)/c::sonar_sections;
                return vec3(c::sonar_x*std::cos(angle),c::sonar_y*std::sin(angle),0)*band;
            };
            const float outer=1+c::sonar_edge;
            b.quad(tip(0,1),tip(0,outer),tip(c::sonar_tick,outer),tip(c::sonar_tick,1),
                   i%int(c::sonar_pips)==0?c::white:line);
        }
    }
    return light(b,c::alpha);
}

// A broken perimeter makes the return readable without relying on green.
// The unlit mesh is below the troughs, so the normal refraction, absorption
// and Fresnel response of the water apply on every preset.
Scene echoLight() {
    Batch b;
    const auto point=[](float angle,float radius) {
        return radius*vec3(std::cos(angle),0,std::sin(angle));
    };
    const auto arc=[&](float a,float d,float inner,float outer,vec3 rim,vec3 tip) {
        const auto start=b.next();
        b.quad(point(a,inner),point(d,inner),point(d,outer),point(a,outer),rim);
        b.mesh.vertices[start+2].color={tip,1};
        b.mesh.vertices[start+3].color={tip,1};
    };
    const auto count=int(c::sonar_sections);
    for(int i=0;i<count;++i) {
        const auto a=turn*float(i)/c::sonar_sections;
        const auto step=turn/c::sonar_sections;
        const float peak=1-c::echo_band;
        const auto crest=i%int(c::sonar_pips)==0?c::echo_tip:c::sonar;
        arc(a,a+step,peak-c::echo_band,peak,c::echo_edge,crest);
        arc(a,a+step,peak,1,crest,c::echo_edge);
        arc(a,a+step*c::sonar_tick,1+c::echo_band,1+2*c::echo_band,c::echo_tip,c::echo_edge);
    }
    return light(b,c::alpha);
}

void ping(Stage& stage,Prop& pulse,const sim::Encounter& f,float lag,vec3 eye,float& sweep,bool changed) {
    const auto at=f.hud.waypoint;
    const auto range=glm::length(vec3(at.x,0,at.z)-eye);
    if(range>=c::echo_far_m){pulse.hide(stage);return;}
    const auto t=glm::fract(std::max(0.f,float(f.ticks)*sim::tick-lag)/c::echo_period_s);
    const auto radius=std::lerp(c::echo_start_m,c::echo_end_m,t);
    // Ease the return up from depth and sink it again before the reset.
    const auto fade=std::max({1-glm::smoothstep(0.f,c::echo_rise,t),glm::smoothstep(c::echo_fall,1.f,t),
                             glm::smoothstep(c::echo_near_m,c::echo_far_m,range)});
    const auto y=-c::echo_depth_m-fade*fade*c::echo_sink_m;
    const auto marker=glm::translate(mat4(1),vec3(at.x,y,at.z));
    pulse.pose(stage,glm::scale(marker,vec3(radius,1,radius)),changed||t<sweep);
    sweep=t;
}

Scene guideLight() {
    Batch b;
    outline(b,c::amber,[](float t) {
        const auto low=c::chevron_tip_m+c::chevron_stroke_m*t;
        const auto high=low+c::chevron_height_m;
        return std::array{vec3(-c::chevron_width_m,high,0),vec3(0,low,0),vec3(c::chevron_width_m,high,0)};
    });
    return light(b,c::alpha);
}

Scene vapour() {
    Batch b;
    for(float side:{-1.f,1.f}) {
        const auto tip=[&](float u) {
            const auto line=glm::mix(c::streamer_start,c::streamer_end,u);
            return vec3(side*line.x,line.y+side*c::curl_m*std::sin(turn*u),line.z);
        };
        const auto radius=[](float u) {
            return std::lerp(c::streamer_thin_m,c::streamer_thick_m,std::sqrt(u));
        };
        for(int i=0;i<int(c::streamer_steps);++i) {
            const auto a=float(i)/c::streamer_steps,d=float(i+1)/c::streamer_steps;
            const auto start=b.next();
            b.rod(tip(a),tip(d),radius(a),radius(d),c::white,int(c::streamer_sides));
            for(auto k=start;k<b.next();++k) {
                auto& v=b.mesh.vertices[k];
                const auto u=(v.position.z-c::streamer_start.z)/(c::streamer_end.z-c::streamer_start.z);
                v.color.a=std::clamp(1-u,0.f,1.f);
            }
        }
    }
    return light(b,c::trail_alpha);
}

void ensure(Stage& stage,Prop& prop,const char* name,auto create) {
    if(stage.alive(prop.id))return;
    prop.id=stage.spawn(stage.load(create(),name));
    (void)stage.show(prop.id,false);
}
} // namespace

void Course::prepare(Stage& stage,int mission) {
    if(mission==path::precision) {
        ensure(stage,channel,"Channel gate",[]{return gateLight(false);});
        ensure(stage,chevron,"Satsuma's marker",guideLight);
        ensure(stage,streamers,"Wing vapour",vapour);
    } else if(mission==path::submarine) {
        ensure(stage,sonar,"Sonar gate",[]{return gateLight(true);});
        ensure(stage,pulse,"Hydrophone return",echoLight);
    }
}
void Course::hide(Stage& stage) {
    channel.hide(stage);
    sonar.hide(stage);
    pulse.hide(stage);
    chevron.hide(stage);
    streamers.hide(stage);
    checkpoint=gate=-1;
}
void Course::place(Stage& stage,const sim::Encounter& f,float lag,vec3 eye) {
    if(f.result==sim::Result::flying&&sim::outbound::sonar(f)) {
        channel.hide(stage);
        chevron.hide(stage);
        streamers.hide(stage);
        sonar.hide(stage);
        if(!stage.alive(pulse.id))prepare(stage,f.mission);
        const auto phase=int(f.route.phase);
        const bool changed=phase!=checkpoint||gate!=f.route.station||high!=f.route.high;
        ping(stage,pulse,f,lag,eye,sweep,changed);
        checkpoint=phase;
        gate=f.route.station;
        high=f.route.high;
        return;
    }
    pulse.hide(stage);
    if(!path::survey(f)||f.result!=sim::Result::flying) {
        hide(stage);
        return;
    }
    const bool undersea=f.mission==path::submarine;
    auto& marker=undersea?sonar:channel;
    (undersea?channel:sonar).hide(stage);
    if(!stage.alive(marker.id))prepare(stage,f.mission);
    const bool next=checkpoint!=int(f.beat)||gate!=f.hud.gate;
    // The approach follows Satsuma along the coast. The fixed gate
    // belongs to the final channel axis, after the formation turns in.
    if(!undersea&&sim::outbound::active(f))marker.hide(stage);
    else marker.pose(stage,formation::gate(f),next);
    checkpoint=int(f.beat);
    gate=f.hud.gate;
    const auto& lead=f.vessels.front();
    if(!undersea&&lead.kind==sim::Kind::guide&&formation::visible(lead)) {
        const auto pose=formation::pose(lead,lag);
        chevron.pose(stage,pose);
        streamers.pose(stage,pose);
    } else {
        chevron.hide(stage);
        streamers.hide(stage);
    }
}
} // namespace art
