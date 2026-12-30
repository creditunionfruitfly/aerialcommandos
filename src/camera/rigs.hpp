#pragma once
#include "moves.hpp"
#include "art/round.hpp"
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
#include "sim/campaign.hpp"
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
    state.jumps=jet.discontinuities;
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
    struct Steering {
        int slot{-1}, ticks{};
        glm::vec3 velocity{0.f};
    } last;
  public:
    cam::Director cameras;
    View view=View::chase;
    glm::vec2 glance{0.f};
    bool track{}, ride{}, looking{};
    unsigned guesses{};
    float lag{}; // Time between the displayed pose and the last completed tick.

    void beforeTick(const sim::Encounter& fight) {
        last.slot=fight.hud.ride;
        if(last.slot<0)return;
        const auto& round=fight.shots[std::size_t(last.slot)];
        last.ticks=round.ticks;
        last.velocity=round.velocity;
    }

    Rigs() {
        cameras.nearClip=clipping::near_m;
        cameras.farClip=clipping::far_m;
    }
    void reset() {
        bank=lag=0; last={}; glance=glm::vec2(0.f); track=ride=looking=false; cameras.cut();
    }
    void cycle() {
        view=view==View::chase?View::cockpit:view==View::cockpit?View::portrait:View::chase;
        glance=glm::vec2(0.f);
    }
    void offer(const sim::State& jet,const sim::Encounter& fight,float dt,float fov,bool steady,bool cinema) {
        using namespace rig_view;
        const glm::vec3 up(0,1,0);
        const float speed=std::clamp(jet.speed/high_speed,0.f,1.f);
        cam::Lens lens{.frame=loofah::min_aspect};
        if(cinema) { lens.shutter=shutter; lens.stop=aperture; }
        const auto lookAngle=std::min(clipping::fov_max_deg,fov+(steady?0.f:speed*fov_swell_deg));
        const auto line=sim::forward(jet.heading,jet.climb);
        // Keep approaching surface targets above the tail. Framing belongs to
        // the whole sortie so locks, misses and checkpoint retries never jolt it.
        const bool surface=fight.mission==sim::campaign::swans||fight.mission==sim::campaign::barges||
                           fight.mission==sim::campaign::submarine;
        const auto aim=jet.position+up*(chase_aim_m+(surface?surface_aim_m:0.f));
        const auto eye=jet.position-line*(chase_back_m+speed*chase_extra_m)+
                       up*(chase_up_m+chase_up_speed_m*speed+(surface?surface_eye_m:0.f));
        bank=std::lerp(bank,std::sin(jet.bank)*chase_bank,1-std::exp(-chase_response*dt));
        auto chase=cam::look(eye,aim,lens.fov(glm::radians(lookAngle)),steady?0.f:bank);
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
                const auto pose=art::roundAt(m,jetPose(jet),lag);
                // A held Z can precede launch. Stay on the aircraft until the
                // store has cleared its sling and is following its own path.
                if(pose.age<fruit_art::launch_s)return;
                const auto at=pose.position+up*ride_up_m;
                auto carrot=cam::look(at-glm::normalize(m.velocity)*ride_back_m,at,chase.lens);
                carrot.sight=pose.position;
                carrot.jumps=std::uint64_t(fight.hud.ride)+1;
#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
                // Each steering velocity covers one whole tick. Estimate the
                // tangent at the displayed fraction from the two midpoints.
                auto tangent=m.velocity;
                if(last.slot==fight.hud.ride&&m.ticks==last.ticks+1)
                    tangent+=(m.velocity-last.velocity)*(.5f-lag/sim::tick);
                carrot.sightVelocity=tangent;
#endif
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
