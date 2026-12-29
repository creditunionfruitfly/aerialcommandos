#pragma once
#include "moves.hpp"
#include "clipping.hpp"
#include "rig_view.hpp"
#include "loofah.hpp"
#include "cam_chase.hpp"
#include "cam_cockpit.hpp"
#include "cam_pilot.hpp"
#include "cam_carrot.hpp"
#include "cam_free_look.hpp"
#include "cam_target.hpp"
#include "cam_photo.hpp"
#include "cam_film.hpp"
#include "sim/combat.hpp"
#include <engine/render/camera-director.hpp>
#include <engine/render/camera-shots.hpp>
#include <algorithm>

namespace flight_camera {
namespace cam = engine::camera;
enum class View { chase, cockpit, portrait, free, target, carrot, film, photo };
// The director sees the same point and the same time as the drawn model.
// Set these after placing any local camera in the aircraft's world frame.
inline void followJet(cam::State& state,const sim::State& jet) {
    state.sight=jet.position;
#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
    state.sightVelocity=jet.velocity;
#endif
}
inline cam::State pilot(const sim::State& jet) {
    const auto lens=cam::Lens{.focal=cam_pilot::lens_mm}.fov(glm::radians(rig_view::pilot_fov));
    auto s=cam::within(jetPose(jet),cam::look(rig_view::pilot,rig_view::pilot_aim,lens));
    followJet(s,jet);
    return s;
}

class Rigs {
    float bank{};
  public:
    cam::Director cameras;
    View view=View::chase;
    glm::vec2 glance{};
    bool track{}, ride{}, looking{};
    unsigned guesses{};

    Rigs() {
        cameras.nearClip=clipping::near_m;
        cameras.farClip=clipping::far_m;
    }
    void reset() {
        bank=0; glance={}; track=ride=looking=false; cameras.cut();
    }
    void cycle() {
        view=view==View::chase?View::cockpit:view==View::cockpit?View::portrait:View::chase;
        glance={};
    }
    void offer(const sim::State& jet,const sim::Encounter& fight,float dt,float fov,bool steady,bool cinema) {
        using namespace rig_view;
        const glm::vec3 up(0,1,0);
        const float speed=std::clamp(jet.speed/high_speed,0.f,1.f);
        cam::Lens lens{.frame=loofah::min_aspect};
        if(cinema) { lens.shutter=shutter; lens.stop=aperture; }
        const auto lookAngle=std::min(clipping::fov_max_deg,fov+(steady?0.f:speed*fov_swell_deg));
        const auto line=sim::forward(jet.heading,jet.climb);
        const auto eye=jet.position-line*(chase_back_m+speed*chase_extra_m)+up*(chase_up_m+chase_up_speed_m*speed);
        bank=std::lerp(bank,std::sin(jet.bank)*chase_bank,1-std::exp(-chase_response*dt));
        auto chase=cam::look(eye,jet.position+up*chase_aim_m,lens.fov(glm::radians(lookAngle)),steady?0.f:bank);
        followJet(chase,jet);
        chase.focus=jet.position;
        cam::State base=chase;
        if(view==View::chase) {
            cameras.offer(view,base,{int(cam_chase::priority),cam_chase::blend_s,cam_cockpit::blend_s,"Chase"});
        } else if(view==View::cockpit) {
            auto seat=shoulder;
            if(!steady) seat.y-=lean_m*std::tanh(jet.load-1);
            base=cam::within(jetPose(jet),cam::look(seat,shoulder_aim,lens.fov(glm::radians(fov))));
            if(steady)base.roll=0;
            followJet(base,jet);
            base.focus=jet.position+line*high_speed;
            cameras.offer(view,base,{int(cam_cockpit::priority),cam_cockpit::blend_s,cam_cockpit::blend_s,"Cockpit"});
        } else {
            base=pilot(jet);
            cameras.offer(view,base,{int(cam_cockpit::priority),cam_pilot::blend_s,cam_pilot::blend_s,"Pilot"});
        }
        if(looking) {
            base.yaw+=glance.x;
            const float limit=glm::radians(look_max_deg);
            base.pitch=std::clamp(base.pitch+glance.y,-limit,limit);
            if(view==View::chase) {
                const auto aim=jet.position+up*chase_aim_m;
                base.eye=aim-base.forward()*glm::distance(eye,aim);
                base.pivot=aim;
            }
            cameras.offer(View::free,base,{int(cam_free_look::priority),cam_free_look::blend_s,
                                           cam_free_look::blend_s,"Free look"});
        } else if(track && fight.hud.target>=0 && fight.hud.distance>distance_tolerance_m) {
            const auto path=fight.hud.aim-jet.position;
            const auto sight=glm::normalize(path);
            auto target=cam::look(jet.position-sight*target_back_m+up*target_up_m,
                                  jet.position+path*.5f,chase.lens);
            followJet(target,jet);
            cameras.offer(View::target,target,{int(cam_target::priority),cam_target::blend_s,cam_target::blend_s,"Target"});
        }
        if(ride && fight.hud.ride>=0) {
            const auto& m=fight.shots[std::size_t(fight.hud.ride)];
            if(m.active && glm::length(m.velocity)>distance_tolerance_m) {
                auto carrot=cam::look(m.position-glm::normalize(m.velocity)*ride_back_m+up*ride_up_m,
                                      m.position+up*ride_up_m,chase.lens);
                carrot.sight=m.position;
                cameras.offer(View::carrot,carrot,{int(cam_carrot::priority),cam_carrot::enter_s,
                                                  cam_carrot::leave_s,"Carrot"});
            }
        }
    }
    void step(float dt) {
        cameras.step(dt);
        if(cameras.changed()==cam::Change::guess) ++guesses;
    }
};
} // namespace flight_camera
