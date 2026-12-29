// Header-only renderer integration test. The GLM-only cpu preset stays independent.
#include "camera/rigs.hpp"
#include "play_data.hpp"
#include "film/reel.hpp"
#include <engine/render/origin.hpp>
#include <array>
#include <iostream>

int main() {
    using namespace flight_camera;
    constexpr std::array<float,12> intervals{.0001f,.023f,.1f,.006f,.021f,.015f,.027f,.011f,.014f,.031f,.009f,.016f};
    for(float fixed:{1.f/opening::fps,sim::tick,0.f}) {
        Rigs rigs;
        film::Reel reel;
        reel.play();
        unsigned frames=0,cuts=0;
        std::uint64_t shot{};
        while(reel.step(rigs,fixed>0?fixed:intervals[frames%intervals.size()],false)) {
            const auto number=rigs.cameras.frame(1280,720).number;
            if(number!=shot){++cuts;shot=number;}
            if(++frames>20000||rigs.guesses||!std::isfinite(glm::length(rigs.cameras.shown().eye))) {
                std::cerr<<frames<<" "<<reel.time()<<" "<<rigs.cameras.why()<<"\n";
                return 3;
            }
        }
        if(cuts!=std::size(opening::shots)||(fixed>0&&frames!=unsigned(std::lround(opening::seconds/fixed))))return 4;
        std::cout<<cuts<<" declared opening shots in "<<frames<<" frames, zero guessed cuts.\n";
    }
    const sim::Encounter fight{};
    for (auto mode:{View::chase,View::cockpit,View::portrait}) {
        Rigs rigs;
        rigs.view=mode;
        sim::State current=sim::airStart(sim::Mode::easy,{0,320,0},0,330);
        sim::State previous=current;
        double behind=0,shownTime=0;
        unsigned frame=0,shifts=0;
        double origin=0;
        std::uint64_t first=0;
        while(shownTime<1200.) {
            behind+=intervals[frame++%intervals.size()];
            while(behind>=sim::tick) {
                previous=current;
                ++current.ticks;
                current.position.z=float(-330.*double(current.ticks)*sim::tick-origin);
                current.bank=std::sin(float(current.ticks)*sim::tick);
                behind-=sim::tick;
            }
            if(!current.ticks)continue;
            const float alpha=float(behind/sim::tick);
            const double time=double(previous.ticks)*sim::tick+behind;
            const float dt=float(time-shownTime);
            if(dt<play_data::min_pose_s)continue;
            if(std::abs(current.position.z)>=play_data::step_m) {
                const float offset=std::round(current.position.z);
                origin+=offset;
                engine::shiftOrigin(glm::vec3(0,0,-offset),previous.position,current.position,rigs.cameras);
                ++shifts;
            }
            const auto shown=sim::interpolate(previous,current,alpha);
            shownTime=time;
            rigs.offer(shown,fight,dt,68,false,false);
            rigs.step(dt);
            const auto number=rigs.cameras.frame(1280,720).number;
            if(!first)first=number;
            if(number!=first || rigs.guesses || !rigs.cameras.live(mode) ||
               !std::isfinite(glm::length(rigs.cameras.shown().eye)) ||
               glm::distance(rigs.cameras.shown().sight.value(),shown.position)>.001f) {
                std::cerr<<frame<<" "<<rigs.cameras.why()<<"\n";
                return 1;
            }
        }
        if(shifts<90)return 2;
        std::cout<<shifts<<" origin changes. "<<rigs.cameras.why()<<" over "<<frame<<" uneven frames. "<<rigs.guesses<<" guessed cuts.\n";
    }
}
