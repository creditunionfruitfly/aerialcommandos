#include "game/bookmark.hpp"
#include <limits>

int main() {
    game::Logbook save;
    if(!save.valid(15)||save.position!=glm::vec3(0.f)||save.campaignJet!=sim::Jet::tangent||
       save.freeJet!=sim::Jet::tangent) return 1;
    save.mark(sim::airStart(sim::Mode::sim,{84,326,810},.8f,200,sim::Jet::zephyrPeel),{4096,0,4096},3);
    save.start(sim::Mode::easy,1,sim::Jet::pulpWagon);
    save.medals[0]=5;
    const auto jet=save.resume();
    if(!save.valid(15) || !save.campaign || !save.freeFlight || jet.mode!=sim::Mode::sim ||
       save.campaignJet!=sim::Jet::pulpWagon || jet.jet!=sim::Jet::zephyrPeel ||
       jet.position!=glm::vec3(4180,326,4906) || std::abs(jet.speed-200.f)>.01f) return 2;
    for (int i=0;i<8;++i) {
        auto bad=save;
        switch(i) {
            case 0: bad.position.y=std::numeric_limits<float>::quiet_NaN(); break;
            case 1: bad.mission=-1; break;
            case 2: bad.beat=99; break;
            case 3: bad.speed=std::numeric_limits<float>::infinity(); break;
            case 4: bad.destination=15; break;
            case 5: bad.medals.clear(); break;
            case 6: bad.campaignJet=sim::Jet(-1); break;
            case 7: bad.freeJet=sim::Jet(3); break;
        }
        if(bad.valid(15)) return 3;
    }
    save.mark(sim::onRunway(sim::Mode::easy,sim::Jet::pulpWagon),glm::vec3(0.f),0);
    if(!save.resume().grounded || save.resume().jet!=sim::Jet::pulpWagon || save.medals[0]!=5) return 4;
    save.start(sim::Mode::sim,2);
    if(save.campaignJet!=sim::Jet::tangent || save.resume().jet!=sim::Jet::pulpWagon ||
       save.freeMode!=int(sim::Mode::easy) || save.medals[0]!=5) return 5;
    return 0;
}
