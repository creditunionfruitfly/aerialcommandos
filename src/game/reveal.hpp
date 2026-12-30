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
namespace reveal_edit {
#include "reveal.inc"
static_assert(shots[0].seconds==peel_data::reveal_s&&shots[1].seconds==gag_data::boss_seconds);
static_assert(camera1[0].focal==cam_pilot::lens_mm);
}

// A separate presentation copy lets the live sub rise without moving a
// simulation chamber, changing aim, or advancing the pilot's checkpoint.
class Reveal {
    ::film::Skip skip;
    engine::camera::Film cut{reveal_edit::shots};
    double clock{};
    glm::vec3 centre{};
    bool running{},start{};
    void offer(flight_camera::Rigs& views,const sim::State& jet,bool steady) const {
        namespace camera=engine::camera;
        const auto& move=reveal_edit::shots[cut.shot()];
        auto shot=steady?camera::sample(move.keys,move.seconds*.5f):cut.state();
        shot.lens.sensor=reveal_edit::sensors[cut.shot()];
        if(steady)shot.lens.shutter=shot.lens.stop=0;
        if(portrait()) {
            shot=camera::within(jetPose(jet),shot);
            shot.sight=jet.position;
        } else {
            const float heading=staged.vessels[2].heading;
            const auto forward=sim::forward(heading,0);
            const auto side=glm::vec3(-forward.z,0,forward.x);
            const glm::mat4 hull{glm::vec4(side,0),glm::vec4(0,1,0,0),glm::vec4(-forward,0),glm::vec4(centre,1)};
            shot=camera::within(hull,shot);
            shot.sight=centre;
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
    std::string_view shot() const {return reveal_edit::names[cut.shot()];}
    void begin(const sim::Encounter& f,flight_camera::Rigs& views,audio::Deck& deck) {
        clock=0; delta=0; spray=false;
        staged=f;
        staged.eventCount=0;
        staged.bottle={};
        centre=f.vessels[2].position;
        centre.y=0;
        running=start=true;
        skip.reset();
        cut.play();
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
            cut.stop();
            views.reset();
            running=false;
            return false;
        }
        cut.update(after-cut.time());
        if(cut.passed(reveal))views.cameras.cut();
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
