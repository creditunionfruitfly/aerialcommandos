#include "outbound.hpp"

namespace {
using namespace route_rehearsal;

// Even at the indicated speed limit a level pass must contain a full
// three seconds of travel inside the service sphere.
constexpr auto halfPass=swan_data::tank_approach_mps*juice_data::rearm_s*.5f;
static_assert(halfPass*halfPass+juice_data::rearm_lane_m*juice_data::rearm_lane_m<
              juice_data::rearm_distance_m*juice_data::rearm_distance_m);

// Follow the prompts from each actual refuelling checkpoint, including
// the part of the three-second refill after the blimp passes behind us.
bool refill(int mission,Phase phase,Mode mode,Jet type,int delay) {
    Profile p;
    p.start(mode,int(Difficulty::regular),type);
    for(int n=1;n<mission;++n)p.medals[std::size_t(n-1)]=3;
    p.select(mission);
    p.briefPending=false;
    p.section=int(phase);
    Sortie r(p,true);
    RoutePilot pilot(r,false,delay);
    const auto& f=r.f;
    bool approaching=false,behind=false;
    int attached=0;
    for(int i=0;i<play::ticks(180)&&f.result==Result::flying&&f.route.phase==phase;++i) {
        if(!clearOfTanker(r))return false;
        const auto g=game::outboundGuide(r.jet,f);
        const auto line=forward(r.jet.heading,0);
        const auto toBlimp=f.juiceBox-g.mark;
        if(!g.supply||toBlimp.y!=0||line.x*toBlimp.z-line.z*toBlimp.x<=0)return false;
        if(f.stock.rearm>0) {
            if(f.stock.rearmTicks!=++attached)return false;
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
    // The final service tick emits the event and advances the route together.
    return approaching&&behind&&attached+1==3*hz&&r.log.rearmed==1&&
           f.route.phase!=phase&&f.result==Result::flying;
}
} // namespace

int main() {
    for(auto mode:{Mode::easy,Mode::sim})for(int delay:{usual,2*usual}) {
        for(auto type:{Jet::tangent,Jet::pulpWagon,Jet::zephyrPeel}) {
            if(!refill(route::swans,Phase::tank,mode,type,delay))return 1;
            if(!refill(route::barges,Phase::rack,mode,type,delay))return 2;
            if(!refill(route::submarine,Phase::refillNorth,mode,type,delay))return 3;
            if(!refill(route::submarine,Phase::refillSouth,mode,type,delay))return 4;
        }
    }
}
