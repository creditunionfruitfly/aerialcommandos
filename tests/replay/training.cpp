#include "act.hpp"
#include "game/training.hpp"
#include "sim/fruit.hpp"
#include <deque>
#include <string_view>

namespace {
using namespace act_rehearsal;
using L=game::Lesson;
enum class Timing { queued,readAim,readCircuit,sweep };

// These bearings used to ask for gunfire outside the duck, or a
// steady hold just outside the missile lock cone. Mirror both cases.
bool aiming(Beat beat,float distance,float angle) {
    Sortie run(1,Mode::easy,Jet::tangent,beat);
    run.advance({},{});
    auto& h=run.f.hud;
    if(h.target<0)return false;
    h.hasLead=true;
    h.distance=distance;
    run.f.stock.lock=0;
    run.f.stock.overheated=beat==Beat::parade;
    for(float side:{-1.f,1.f}) {
        const float yaw=run.jet.heading+side*glm::radians(angle);
        h.aim=run.jet.position+glm::vec3(std::sin(yaw),0,-std::cos(yaw))*distance;
        h.lead=fruit::lead(run.jet,h.aim,{});
        if(game::trainingRange(run.jet,run.f)!=(side<0?L::aimLeft:L::aimRight))return false;
    }
    return true;
}

// Follow only what the training HUD asks. No access to the scoring,
// the replay's key times or the positions of the ducks and runway.
bool fly(Jet type,Beat from,int reaction,int nudge=0,Timing timing=Timing::queued) {
    Sortie run(1,Mode::easy,type,from);
    std::deque<L> queued(std::size_t(reaction),L::level);
    auto previous=L::level;
    const auto limit=play::ticks(wet_flight::limit_s);
    bool carrots=false,turned=false,landed=false;
    bool corrected=false;
    int since=0;
    auto seen=L::power;
    for(int i=0;i<limit&&run.f.result==Result::flying;++i) {
        const auto advice=game::lesson(run.jet,run.f,run.origin);
        if(nudge&&(timing==Timing::queued||timing==Timing::readAim)&&advice!=seen&&run.f.beat!=Beat::approach) {
            // No one-frame prompts or conflicting banks during recovery.
            if(i-since<play::ticks(guidance_data::target_time_s))return false;
            if(timing==Timing::readAim) {
                if(i-since<=reaction)return false;
                if(advice==L::fire&&!corrected)return false;
            }
            if(advice==L::aimRight||advice==L::aimLeft) {
                if(seen!=L::level||(!corrected&&((advice==L::aimLeft)!=(nudge>0))))return false;
                corrected=true;
            }
        }
        if(timing==Timing::readCircuit&&run.f.returning&&advice!=seen&&(advice==L::right||advice==L::left)) {
            // On each side the southbound cue must stay readable until
            // the turn toward the runway. No last-second counter-bank.
            if(seen!=L::south||i-since<reaction||advice!=(nudge>0?L::right:L::left)) {
                std::fprintf(stderr,"Circuit %d at tick %d gave cue %d after %d ticks of %d\n",
                             nudge,i,int(advice),i-since,int(seen));
                return false;
            }
            corrected=true;
        }
        if(advice!=seen){since=i;seen=advice;}
        queued.push_back(advice);
        // A pilot who needs time to read ignores a prompt that vanished
        // before the reaction window ended, keeping the previous input.
        const auto cue=timing!=Timing::queued&&i-since<reaction?previous:queued.front();
        queued.pop_front();
        Input in;
        in.throttle=cue==L::power||cue==L::rotate?1.f:0.f;
        in.pitch=float(cue==L::rotate||cue==L::climb)-float(cue==L::descend);
        in.roll=float(cue==L::right||cue==L::circleRight||cue==L::aimRight)
               -float(cue==L::left||cue==L::circleLeft||cue==L::aimLeft);
        // Replay a brief accidental bank three seconds after climb-out.
        if(nudge&&i>=1040&&i<1040+play::ticks(.75f))in.roll=float(nudge);
        carrots|=cue==L::fire;
        turned|=in.roll!=0;
        landed|=cue==L::final;
        run.advance(in,{.guns=cue==L::fire,.missile=cue!=previous&&cue==L::missile,
                        .lock=cue!=previous&&cue==L::switchTarget});
        previous=cue;
    }
    if(run.f.result==Result::won&&run.jet.landed&&landed&&(!nudge||corrected||timing==Timing::sweep)&&
       (from==Beat::approach||turned)&&(from>=Beat::parade||carrots)&&
       run.f.medals==(from==Beat::departure?3:1))return true;
    std::fprintf(stderr,"Training jet %d, start %d, lag %d, beat %d, hits %d, result %d, medals %d\n",
                 int(type),int(from),reaction,int(run.f.beat),run.f.hits,int(run.f.result),run.f.medals);
    return false;
}
} // namespace

int main(int argc,char** argv) {
    // Exhaustive review outside the short CI regressions. A small bank can
    // still leave the duck inside the sight, so require a win and a clean
    // landing here. The targeted tests below require specific corrections.
    if(argc==2&&std::string_view(argv[1])=="--sweep") {
        int passed=0,total=0;
        for(auto type:{Jet::tangent,Jet::pulpWagon,Jet::zephyrPeel})
            for(int delay=0;delay<=play::ticks(1.f);++delay)
                for(int side:{-1,0,1}) {
                    if(fly(type,Beat::departure,delay,side,Timing::sweep))++passed;
                    ++total;
                }
        std::printf("Wet Feet, centered and banked departures, 0 to 1 s response: %d/%d clean landings\n",passed,total);
        return passed==total?0:1;
    }
    if(argc!=1)return 2;
    bool ok=aiming(Beat::range,1400,10)&&aiming(Beat::parade,2500,21);
    // The 53-tick pilot previously missed the leader by less than a metre,
    // overheated, then received the first correction too late to respond.
    ok&=aiming(Beat::range,1469,3.13f);
    for(int delay:{play::ticks(guidance_data::target_time_s),play::ticks(.6f)})
        for(int side:{-1,1})ok&=fly(Jet::tangent,Beat::departure,delay,side);
    for(int side:{-1,1}) {
        ok&=fly(Jet::tangent,Beat::departure,53,side,Timing::readAim);
        ok&=fly(Jet::zephyrPeel,Beat::departure,40,side,Timing::readAim);
        ok&=fly(Jet::tangent,Beat::departure,play::ticks(.9f),side,Timing::readCircuit);
    }
    for(auto type:{Jet::tangent,Jet::pulpWagon,Jet::zephyrPeel})
        for(auto start:{Beat::departure,Beat::range,Beat::parade,Beat::approach})
            for(int delay:{0,play::ticks(guidance_data::target_time_s),play::ticks(.6f),play::ticks(1.f)})
                ok&=fly(type,start,delay);
    return ok?0:1;
}
