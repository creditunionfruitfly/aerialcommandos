#pragma once
#include "camera/rigs.hpp"
#include "film_cut.hpp"
#include "play_data.hpp"
#include <algorithm>
#include <numbers>

namespace film {
struct Position {
    glm::vec3 at;
    float yaw;
};

inline Position sample(const opening::Mover& mover,float frame) {
    const auto& track=mover.keys;
    frame=std::clamp(frame,track.front().frame,track.back().frame);
    const auto it=std::upper_bound(track.begin(),track.end(),frame,
        [](float f,const auto& key){return f<key.frame;});
    const auto& a=*(it-1);
    const auto& b=it==track.end()?a:*it;
    const float t=a.frame==b.frame?0.f:(frame-a.frame)/(b.frame-a.frame);
    return {glm::mix(a.at,b.at,t),a.yaw+std::remainder(b.yaw-a.yaw,2*std::numbers::pi_v<float>)*t};
}

// The film keeps a double clock so a 24 Hz export has exactly 2,160 frames.
// Accumulate very short steps until the same pose interval as in flight.
class Reel {
    engine::camera::Film cut{opening::shots};
    double clock{};
    bool first{};
  public:
    void play(float start=0) {cut.play(start);clock=start;first=true;}
    void stop() {cut.stop();}
    float time() const {return cut.time();}
    std::size_t shot() const {return cut.shot();}
    float frame() const {return 1+time()*opening::fps;}
    engine::camera::State state() const {
        auto pose=cut.state();
        const int subject=opening::sets[shot()].subject;
        // Track the moving convoy through the long-lens orbit. Its velocity,
        // rather than the arc of the dolly, determines subject continuity.
        if(subject>=0)pose.sight=sample(opening::movers[std::size_t(subject)],frame()).at;
        return pose;
    }
    bool step(flight_camera::Rigs& views,float seconds,bool steady) {
        if(!first)clock+=seconds;
        const float dt=float(clock)-time();
        if(!first&&dt<play_data::min_pose_s&&clock<opening::seconds)return true;
        first=false;
        cut.update(dt);
        if(!cut.playing())return false;
        auto pose=state();
        if(steady)pose.lens.stop=pose.lens.shutter=pose.handheld=0;
        views.cameras.offer(flight_camera::View::film,pose,{int(cam_film::priority),0,0,"Bath Time's Over"});
        views.step(dt);
        return true;
    }
};
} // namespace film
