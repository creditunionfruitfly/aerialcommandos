#pragma once
#include "recorder_data.hpp"
#include "sim/campaign.hpp"
#include <algorithm>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace game::dolly {
struct Path {
    std::string_view name;
    int mission;
    float lens, minimum, maximum;
    std::span<const glm::vec3> points;
};
#include "dollies.inc"

struct Frame {
    sim::State jet;
    sim::Encounter fight;
    glm::vec3 origin{};
    double time{};
    float lag{};
};

enum class Moment { arrival, pass, launch, find, surface, span, landing };

// One rolling window and one winning clip. Allocated on the first sortie,
// reused on replay. A long flight cannot increase the memory budget.
class Recorder {
    static constexpr int stride=int(easy::tick_hz/recorder_data::sample_hz);
    static_assert(stride>=1&&stride*recorder_data::sample_hz==easy::tick_hz);
    static constexpr float pace=recorder_data::playback_rate;
    static constexpr auto capacity=std::size_t(recorder_data::sample_hz*recorder_data::duration_s*pace)+2;
    static constexpr float tail=(recorder_data::duration_s-recorder_data::highlight_s)*pace;
    static_assert(pace>0&&tail>0&&capacity>=2);
    std::vector<Frame> ring,clip;
    std::size_t first{},count{};
    Moment kind{};
    float range{};
    double selected{};
    bool pending{},landed{};
    sim::State anchor;
    glm::vec3 anchorOrigin{};

    void freeze() {
        clip.clear();
        for(std::size_t i=0;i<count;++i)clip.push_back(ring[(first+i)%capacity]);
        pending=false;
    }
    void choose(const sim::State& jet,const sim::Encounter& f,glm::vec3 origin,Moment what) {
        if(what<kind||(what==kind&&range<=f.hud.distance))return;
        kind=what;
        range=f.hud.distance;
        selected=double(f.ticks)*sim::tick;
        anchor=jet;
        anchorOrigin=origin;
        pending=true;
    }
  public:
    void reset() {
        first=count=0;
        clip.clear();
        kind=Moment::arrival;
        range=std::numeric_limits<float>::infinity();
        selected=0;
        pending=landed=false;
    }
    void record(const sim::State& jet,const sim::Encounter& f,glm::vec3 origin) {
        if(!f.campaign||f.result==sim::Result::lost)return;
        if(ring.empty()) {
            ring.resize(capacity);
            clip.reserve(capacity);
        }
        if(jet.landed&&!landed)choose(jet,f,origin,Moment::landing);
        landed=jet.landed;
        for(int i=0;i<f.eventCount;++i) {
            const auto& event=f.events[std::size_t(i)];
            if(event.cue==sim::Cue::pop)choose(jet,f,origin,Moment::pass);
            if(event.cue==sim::Cue::firedMissile||event.cue==sim::Cue::droppedOrange)
                choose(jet,f,origin,sim::campaign::boss(f)?Moment::surface:Moment::launch);
            if(event.cue==sim::Cue::medal&&event.subject==4)choose(jet,f,origin,Moment::find);
            if(event.cue==sim::Cue::checkpoint&&f.mission==sim::campaign::precision&&
               f.beat==sim::campaign::final&&!f.beatTicks)choose(jet,f,origin,Moment::span);
        }
        const bool finish=f.result==sim::Result::won;
        if(f.ticks%stride!=0&&!finish)return;
        const double now=double(f.ticks)*sim::tick;
        auto& sample=ring[(first+count)%capacity];
        sample.jet=jet;
        sample.fight=f;
        sample.fight.eventCount=0;
        sample.origin=origin;
        sample.time=now;
        if(count<capacity)++count; else first=(first+1)%capacity;
        if(finish&&clip.empty()&&!pending)choose(jet,f,origin,Moment::arrival);
        if(pending&&(finish||now-selected>=tail))freeze();
    }
    bool ready() const {return clip.size()>1&&duration()>=recorder_data::minimum_s;}
    Moment highlight() const {return kind;}
    float duration() const {
        return clip.size()<2?0.f:float((clip.back().time-clip.front().time)/pace);
    }
    std::span<const Frame> samples() const {return clip;}
    sim::State subject(glm::vec3 origin) const {
        auto jet=anchor;
        jet.position+=anchorOrigin-origin;
        return jet;
    }
    // A clip may span multiple floating origins. Translate both bracketing
    // poses into the one stationary frame used by the dolly before blending.
    void pose(float seconds,glm::vec3 origin,Frame& out) const {
        if(!ready())return;
        const auto t=std::clamp(clip.front().time+double(seconds)*pace,clip.front().time,clip.back().time);
        auto end=std::lower_bound(clip.begin(),clip.end(),t,[](const Frame& frame,double at){return frame.time<at;});
        if(end==clip.end())--end;
        const auto& b=*end;
        const auto& a=end==clip.begin()?b:*(end-1);
        auto left=a.jet,right=b.jet;
        left.position+=a.origin-origin;
        right.position+=b.origin-origin;
        const auto blend=b.time>a.time?float((t-a.time)/(b.time-a.time)):0.f;
        out.jet=left.discontinuities==right.discontinuities?sim::interpolate(left,right,blend):right;
        out.fight=b.fight;
        sim::shift(out.fight,origin-b.origin);
        out.origin=origin;
        out.time=t;
        out.lag=float(b.time-t);
    }
};
} // namespace game::dolly
