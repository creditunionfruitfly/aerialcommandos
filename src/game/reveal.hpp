#pragma once
#include "boss_data.hpp"
#include "film/briefing.hpp"
#include "game/gags.hpp"
#include "gag_data.hpp"
#include "peel_data.hpp"
#include "reveal_data.hpp"
#include "sim/campaign.hpp"
#include <algorithm>

namespace game {
// A separate presentation copy lets the live sub rise without moving a
// simulation chamber, changing aim, or advancing the pilot's checkpoint.
class Reveal {
    ::film::Skip skip;
    double clock{};
    glm::vec3 centre{};
    bool running{},start{};
    void offer(flight_camera::Rigs& views,const sim::State& jet,bool steady) const {
        using namespace reveal_data;
        namespace camera=engine::camera;
        camera::State shot;
        if(portrait()) {
            const float sensor=2*cam_pilot::lens_mm*std::tan(glm::radians(portrait_fov_deg)*.5f);
            const auto lens=camera::Lens{.focal=cam_pilot::lens_mm,.sensor=sensor};
            shot=camera::within(jetPose(jet),camera::look(portrait_eye,portrait_aim,lens));
            shot.sight=jet.position;
            shot.focus=glm::vec3(jetPose(jet)*glm::vec4(portrait_aim,1));
        } else {
            const auto lens=camera::Lens{}.fov(glm::radians(fov_deg));
            const float heading=staged.vessels[2].heading;
            const auto forward=sim::forward(heading,0);
            const auto side=glm::vec3(-forward.z,0,forward.x);
            const float t=steady?.5f:glm::smoothstep(0.f,peel_data::reveal_s,float(clock));
            const auto offset=glm::mix(camera_in,camera_out,t);
            const auto eye=centre+side*offset.x+glm::vec3(0,offset.y,0)+forward*offset.z;
            const auto target=centre+glm::vec3(0,aim_y_m,0);
            shot=camera::look(eye,target,lens);
            shot.sight=target;
            shot.focus=target;
        }
#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
        shot.sightVelocity=glm::vec3(0);
#endif
        const auto priority=portrait()?cam_pilot::boss_priority:cam_film::priority;
        views.cameras.offer(portrait()?flight_camera::View::portrait:flight_camera::View::film,shot,{int(priority),0,0,
                              portrait()?"Whole bottle":"Big Peel"});
        views.step(delta);
    }
  public:
    sim::Encounter staged;
    float delta{};
    bool spray{};
    bool active() const {return running;}
    bool portrait() const {return clock>=peel_data::reveal_s;}
    sim::State photoSubject(sim::State jet) const {
        if(running&&!portrait())jet.position=centre;
        return jet;
    }
    float time() const {return portrait()?float(clock-peel_data::reveal_s):float(clock);}
    std::string_view shot() const {return portrait()?"Whole bottle":"Big Peel";}
    void begin(const sim::Encounter& f,flight_camera::Rigs& views,audio::Deck& deck) {
        clock=0; delta=0; spray=false;
        staged=f;
        staged.eventCount=0;
        staged.bottle={};
        centre=f.vessels[2].position;
        centre.y=0;
        running=start=true;
        skip.reset();
        views.reset();
        deck.reveal();
    }
    void resume(flight_camera::Rigs& views) {
        skip.reset();
        views.cameras.cut();
    }
    bool update(float seconds,const sim::State& jet,flight_camera::Rigs& views,audio::Deck& deck,bool steady) {
        using namespace reveal_data;
        constexpr auto reveal=peel_data::reveal_s;
        constexpr auto length=reveal+gag_data::boss_seconds;
        delta=start?0:seconds;
        start=false;
        const float before=float(clock);
        skip.update(delta);
        clock=std::min(double(length),clock+delta);
        const float after=float(clock);
        if(skip.amount<1) {
            deck.time(delta);
            if(after>reveal)deck.boss(std::max(0.f,before-reveal),after-reveal);
        }
        if(skip.amount>=1||clock>=length) {
            deck.endBoss();
            views.reset();
            running=false;
            return false;
        }
        if(before<reveal&&portrait())views.cameras.cut();
        staged.reveal=glm::smoothstep(rise_start_s,rise_end_s,after);
        staged.vessels[2].position.y=sim::campaign::scene(staged).wave.front().anchor.y-
                                     peel_data::rise_m*(1-staged.reveal);
        spray=before<spray_s&&after>=spray_s;
        offer(views,jet,steady);
        return true;
    }
    float rigElapsed() const {
        return portrait()&&time()>=boss_data::hush_s&&time()<boss_data::gulp_s?0:delta;
    }
    void paint(ui::Canvas& canvas,const audio::Deck& deck,bool captions) const {
        std::string caption(captions?deck.caption():std::string_view{});
        if(cinema_data::caption_size*(float(caption.size())*.59f+2)>canvas.w-2*cinema_data::caption_gutter&&
           caption.find('\n')==std::string::npos) {
            const auto at=caption.find(' ',caption.size()/2);
            if(at!=std::string::npos)caption[at]='\n';
        }
        ::film::letterbox(canvas,caption,skip.amount);
    }
};
} // namespace game
