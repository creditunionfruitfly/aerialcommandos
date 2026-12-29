// Header-only renderer integration test. The GLM-only cpu preset stays independent.
#include "camera/rigs.hpp"
#include <array>
#include <iostream>

int main() {
    using namespace flight_camera;
    constexpr std::array<float,9> intervals{.006f,.021f,.015f,.027f,.011f,.014f,.031f,.009f,.016f};
    const sim::Encounter fight{};
    for (auto mode:{View::chase,View::cockpit,View::portrait}) {
        Rigs rigs;
        rigs.view=mode;
        sim::State current=sim::airStart(sim::Mode::easy,{0,320,0},0,330);
        sim::State previous=current;
        double behind=0,shownTime=0;
        unsigned frame=0;
        while(shownTime<1200.) {
            behind+=intervals[frame++%intervals.size()];
            while(behind>=sim::tick) {
                previous=current;
                ++current.ticks;
                current.position.z=float(-330.*double(current.ticks)*sim::tick);
                current.bank=std::sin(float(current.ticks)*sim::tick);
                behind-=sim::tick;
            }
            if(!current.ticks)continue;
            const float alpha=float(behind/sim::tick);
            const double time=double(previous.ticks)*sim::tick+behind;
            const auto shown=sim::interpolate(previous,current,alpha);
            const float dt=float(time-shownTime);
            shownTime=time;
            rigs.offer(shown,fight,dt,68,false,false);
            rigs.step(dt);
            if(rigs.guesses || !rigs.cameras.live(mode) ||
               !std::isfinite(glm::length(rigs.cameras.shown().eye)) ||
               glm::distance(rigs.cameras.shown().sight.value(),shown.position)>.001f) {
                std::cerr<<frame<<" "<<rigs.cameras.why()<<"\n";
                return 1;
            }
        }
        std::cout<<rigs.cameras.why()<<" over "<<frame<<" uneven frames. "<<rigs.guesses<<" guessed cuts.\n";
    }
}
