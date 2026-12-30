#include "game/training.hpp"
#include "lesson.hpp"
#include "ui/landing.hpp"
#include <cstdio>

namespace {
bool simApproach() {
    using namespace wet_rehearsal;
    Run run(Mode::sim,Jet::tangent);
    Lesson pilot;
    const auto& f=run.fight;
    const int carried=f.stock.missiles;
    bool slow=false,flare=false;
    for(int i=0;i<maxFlight&&f.result==Result::flying;++i) {
        run.fly(pilot.controls(run,i),engage(f,carried));
        if(!f.returning||run.jet.landed||game::landingCue(run.jet)!=game::LandingCue::ready)continue;
        const auto speed=run.jet.speed;
        const auto pad=ui::simFinal(speed,false,"Left trigger","D-pad right");
        const auto rebound=ui::simFinal(speed,true,"J","K");
        if(speed>handling::touchdown_max_mps) {
            if(flare||!pad.contains("175 kt with Left trigger and D-pad right")||
               !rebound.contains("90 m/s with J and K"))return false;
            slow=true;
        } else {
            if(!slow||!pad.contains("runway at 175 kt")||!rebound.contains("runway at 90 m/s"))return false;
            flare=true;
        }
    }
    return flare&&run.won();
}
} // namespace

int main() {
    using C=game::LandingCue;
    sim::State jet{};
    const auto expect=[&](float gear,float target,float flaps,float flapTarget,C expected) {
        jet.gear=gear;
        jet.body.gearTarget=target;
        jet.flaps=flaps;
        jet.body.flapTarget=flapTarget;
        if(game::landingCue(jet)==expected)return true;
        std::fprintf(stderr,"Wrong landing cue for gear %.2f -> %.2f and flaps %.2f -> %.2f\n",
                     gear,target,flaps,flapTarget);
        return false;
    };
    // Sample the exact control edges as well as motion in both directions.
    constexpr float half=handling::flap_step;
    bool ok=simApproach();
    ok&=expect(0,0,0,0,C::gear);
    ok&=expect(0,1,0,0,C::moving);
    ok&=expect(handling::gear_safe,1,half,half,C::moving);
    ok&=expect(1,1,0,0,C::flaps);
    ok&=expect(1,1,half,half,C::flaps);
    ok&=expect(1,1,half,1,C::moving);
    ok&=expect(1,1,1,1,C::ready);
    ok&=expect(1,0,1,1,C::moving);
    ok&=expect(1,1,1,half,C::moving);
    ok&=expect(0,0,1,1,C::gear);
    return ok?0:1;
}
