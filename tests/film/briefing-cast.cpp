#include "film/briefing-cast.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

int main() {
    using film::BriefingCast;
    constexpr BriefingCast full{}, steps{.tanker=false}, call{.officer=false,.tanker=false},
                           name{.aircraft=false,.tanker=false};
    for(auto mode:{sim::Mode::easy,sim::Mode::sim})for(auto jet:{sim::Jet::tangent,sim::Jet::pulpWagon,sim::Jet::zephyrPeel}) {
        auto pilot=sim::onRunway(mode,jet);
        auto fight=sim::wetFeet(pilot);
        auto expect=[&](const char* shot,double aspect,BriefingCast wanted,glm::vec3 origin=glm::vec3(0.f)) {
            if(film::briefingCast(shot,aspect,pilot,fight,origin)!=wanted) {
                std::fprintf(stderr,"Wrong cast for %s, aspect %.17g, jet %d, mode %d\n",shot,aspect,int(jet),int(mode));
                std::abort();
            }
        };
        constexpr double narrow=4./3,wide=47./20;
        for(double aspect:{narrow,16./10,16./9,21./9,wide}) {
            expect("B01_Step",aspect,steps);
            expect("B02_Call",aspect,call);
            expect("B03_Name",aspect,name);
            expect("future",aspect,full);
        }
        // No canvas or manual selection, and a move across either edge.
        for(double aspect:{0.,std::nextafter(narrow,0.),std::nextafter(wide,3.),
                           32./9,std::numeric_limits<double>::quiet_NaN()}) {
            expect("B01_Step",aspect,full);
            expect("B02_Call",aspect,full);
            expect("B03_Name",aspect,full);
        }
        expect("B02_Call",wide,call);
        expect("B02_Call",32./9,full);
        expect("B02_Call",narrow,call);
        expect("B03_Name",narrow,name);
        expect("B03_Name",narrow,full,{1,0,0});
        pilot.gear=0;
        expect("B03_Name",narrow,full);
        pilot=sim::onRunway(mode,jet);
        pilot.position.z+=1;
        expect("B01_Step",wide,full);
        pilot=sim::onRunway(mode,jet);
        pilot.heading=1;
        expect("B03_Name",narrow,full);
        pilot=sim::onRunway(mode,jet);
        fight.juiceBox.x+=1;
        expect("B01_Step",wide,full);
        fight=sim::wetFeet(pilot);
        fight.campaign=false;
        expect("B03_Name",wide,full);
        fight=sim::wetFeet(pilot,sim::Beat::range);
        expect("B02_Call",narrow,full);
    }
}
