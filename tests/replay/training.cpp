#include "act.hpp"
#include "game/training.hpp"
#include <deque>

namespace {
using namespace act_rehearsal;
using L=game::Lesson;

// Follow only what the training HUD asks. No access to the scoring,
// the replay's key times or the positions of the ducks and runway.
bool fly(Jet type,Beat from,int reaction) {
    Sortie run(1,Mode::easy,type,from);
    std::deque<L> queued(std::size_t(reaction),L::level);
    auto previous=L::level;
    const auto limit=play::ticks(wet_flight::limit_s);
    bool carrots=false,turned=false,landed=false;
    for(int i=0;i<limit&&run.f.result==Result::flying;++i) {
        queued.push_back(game::lesson(run.jet,run.f,run.origin));
        const auto cue=queued.front();
        queued.pop_front();
        Input in;
        in.throttle=cue==L::power||cue==L::rotate?1.f:0.f;
        in.pitch=float(cue==L::rotate||cue==L::climb)-float(cue==L::descend);
        in.roll=float(cue==L::right||cue==L::circleRight)-float(cue==L::left||cue==L::circleLeft);
        carrots|=cue==L::fire;
        turned|=in.roll!=0;
        landed|=cue==L::final;
        run.advance(in,{.guns=cue==L::fire,.missile=cue!=previous&&cue==L::missile,
                        .lock=cue!=previous&&cue==L::switchTarget});
        previous=cue;
    }
    if(run.f.result==Result::won&&run.jet.landed&&landed&&
       (from==Beat::approach||turned)&&(from>=Beat::parade||carrots)&&
       run.f.medals==(from==Beat::departure?3:1))return true;
    std::fprintf(stderr,"Training jet %d, start %d, lag %d, beat %d, hits %d, result %d, medals %d\n",
                 int(type),int(from),reaction,int(run.f.beat),run.f.hits,int(run.f.result),run.f.medals);
    return false;
}
} // namespace

int main() {
    bool ok=true;
    for(auto type:{Jet::tangent,Jet::pulpWagon,Jet::zephyrPeel})
        for(auto start:{Beat::departure,Beat::range,Beat::parade,Beat::approach})
            for(int delay:{0,play::ticks(guidance_data::target_time_s),play::ticks(.6f),play::ticks(1.f)})
                ok&=fly(type,start,delay);
    return ok?0:1;
}
