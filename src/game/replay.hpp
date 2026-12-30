#pragma once
#include "film/briefing.hpp"
#include "game/dolly.hpp"

namespace game {
class Replay {
    dolly::Recorder recording;
    dolly::Track track;
    ::film::Skip skip;
    bool playing{},first{};
    double seconds{};
  public:
    dolly::Frame frame;
    float delta{};
    void reset() {recording.reset();playing=false;}
    void record(const sim::State& jet,const sim::Encounter& f,glm::vec3 origin) {
        recording.record(jet,f,origin);
    }
    bool active() const {return playing;}
    std::string_view shot() const {return track.name();}
    float time() const {return float(seconds);}
    bool prepare(glm::vec3 origin) {return track.choose(recording,origin);}
    void play(flight_camera::Rigs& views,glm::vec3 origin) {
        seconds=0;
        delta=0;
        playing=first=true;
        recording.pose(0.f,origin,frame);
        skip.reset();
        views.reset();
    }
    bool update(float elapsed,flight_camera::Rigs& views,bool steady) {
        skip.update(elapsed);
        if(!first)seconds+=elapsed;
        if(skip.amount>=1||seconds>=recording.duration()) {
            playing=false;
            views.reset();
            return false;
        }
        const auto last=frame.time;
        recording.pose(time(),frame.origin,frame);
        delta=float(frame.time-last);
        if(first||delta>0) {
            views.cameras.offer(flight_camera::View::film,track.shot(frame.jet,steady),
                                {int(dolly::priority),dolly::blend_s,dolly::blend_s,"Dolly"});
            views.step(delta);
        }
        first=false;
        return true;
    }
    void paint(ui::Canvas& canvas,std::string_view caption) const {
        ::film::letterbox(canvas,caption,skip.amount);
        canvas.label("FLIGHT RECORDER",display::margin,10,display::small,ui::amber,ui::Canvas::Align::left,1.5f);
    }
};
} // namespace game
