#include "outbound.hpp"

namespace {
using namespace route_rehearsal;

// Follow the prompts from each actual refuelling checkpoint, including
// the part of the three-second refill after the blimp passes behind us.
bool refill(int mission,Phase phase,Mode mode) {
    Profile p;
    p.start(mode,int(Difficulty::regular),Jet::tangent);
    for(int n=1;n<mission;++n)p.medals[std::size_t(n-1)]=3;
    p.select(mission);
    p.briefPending=false;
    p.section=int(phase);
    Sortie r(p,true);
    RoutePilot pilot(r,false,usual);
    const auto& f=r.f;
    bool approaching=false,behind=false;
    for(int i=0;i<play::ticks(180)&&f.result==Result::flying&&f.route.phase==phase;++i) {
        const auto g=game::outboundGuide(r.jet,f);
        if(f.stock.rearm>0) {
            behind|=glm::dot(f.juiceBox-r.jet.position,r.jet.velocity)<0;
            if(g.task!=Task::stay||g.turn==Guide::Turn::left||g.turn==Guide::Turn::right||
               g.height!=Height::hold||std::abs(g.angle)>swan_data::turn_hold_deg||g.progress!=f.stock.rearm) {
                std::fprintf(stderr,"M%02d mode %d: turn %d at %.1f%% refill, bearing %.2f\n",
                             mission,int(mode),int(g.turn),100*f.stock.rearm,g.angle);
                return false;
            }
        } else approaching|=g.task==Task::rearm;
        pilot.fly(r);
    }
    return approaching&&behind&&r.log.rearmed==1&&f.route.phase!=phase&&f.result==Result::flying;
}
} // namespace

int main() {
    for(auto mode:{Mode::easy,Mode::sim}) {
        if(!refill(route::swans,Phase::tank,mode))return 1;
        if(!refill(route::barges,Phase::rack,mode))return 2;
        if(!refill(route::submarine,Phase::refillNorth,mode))return 3;
        if(!refill(route::submarine,Phase::refillSouth,mode))return 4;
    }
}
