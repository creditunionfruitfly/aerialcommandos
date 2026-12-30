#include "game/training.hpp"
#include <cstdio>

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
    bool ok=expect(0,0,0,0,C::gear);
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
