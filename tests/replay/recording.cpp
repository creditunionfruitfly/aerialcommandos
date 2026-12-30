#include "game/recorder.hpp"
#include "sim/encounter.hpp"

int main() {
    using namespace sim;
    using namespace game::dolly;
    Recorder tape;
    tape.reset();
    State jet{};
    Encounter f{};
    f.campaign=true;
    f.mission=campaign::swans;
    // Force a rebase every second, including in the middle of the roll.
    const auto pivot=play::ticks(8);
    const auto stop=play::ticks(20);
    const glm::vec3 start{8000,300,-10240}, velocity{0,0,-330};
    const glm::vec3 mark{7550,26,-14280};
    glm::vec3 origin{};
    for(int i=0;i<=stop;++i) {
        if(i%play::ticks(1)==0)origin=glm::vec3(8000,0,-10240-i/play::ticks(1)*512);
        jet.position=start+velocity*float(double(i)*tick)-origin;
        jet.velocity=velocity;
        f.vessels[0].position=f.hud.aim=mark-origin;
        f.ticks=i;
        f.eventCount=0;
        if(i==pivot)play::emit(f,Cue::firedMissile,jet.position);
        if(i==stop)f.result=Result::won;
        tape.record(jet,f,origin);
    }
    if(!tape.ready()||tape.highlight()!=Moment::launch||
       std::abs(tape.duration()-recorder_data::duration_s)>.1f)return 1;
    if(glm::distance(tape.subject(origin).position,start+velocity*8.f-origin)>.01f)return 2;
    Frame frame;
    const auto sample=tape.samples();
    const auto before=sample.front();
    for(double time=-.25;time<tape.duration()+.25;time+=1./57.) {
        tape.pose(float(time),origin,frame);
        const auto t=std::clamp(sample.front().time+time*recorder_data::playback_rate,
                                sample.front().time,sample.back().time);
        const auto expected=start+velocity*float(t)-origin;
        if(glm::distance(expected,frame.jet.position)>.01f||std::abs(t-frame.time)>.00001||
           frame.origin!=origin||frame.fight.eventCount||frame.fight.hud.aim!=mark-origin||
           frame.fight.vessels[0].position!=mark-origin||frame.lag<0||
           frame.lag>1.f/recorder_data::sample_hz+.001f)return 3;
    }
    if(sample.front().jet!=before.jet||sample.front().origin!=before.origin||
       sample.front().fight.vessels[0].position!=before.fight.vessels[0].position)return 4;
    tape.reset();
    if(tape.ready()||!tape.samples().empty()||tape.duration()!=0.f)return 5;
    f.result=Result::lost;
    tape.record(jet,f,origin);
    return tape.ready()?6:0;
}
