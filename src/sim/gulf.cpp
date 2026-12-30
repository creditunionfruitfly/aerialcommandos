#include "gulf.hpp"
#include "encounter.hpp"
#include "peel_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::gulf {
namespace {
using glm::vec3;
using play::slot,play::emit;
namespace d=peel_data;
constexpr auto& plan=campaign::plan(campaign::submarine);
constexpr auto radius=plan.beats.front().wave.front().radius;
constexpr auto approach=plan.beats.front().checkpoint;
constexpr vec3 sonars[]{d::left_shore,d::deep_water,d::split};
constexpr vec3 wake[]{d::meet,d::wake_1,d::wake_2,d::wake_3};
constexpr vec3 last[]{d::home_turn,approach};
constexpr campaign::Target high[]{
    {0,Kind::peelboat,d::north_one,radius,d::north_drift_a,d::north_period_a_s},
    {1,Kind::peelboat,d::north_two,radius,d::north_drift_b,d::north_period_b_s},
    {0,Kind::peelboat,d::north_three,radius,d::north_drift_c,d::north_period_c_s},
    {1,Kind::peelboat,d::north_four,radius,d::north_drift_d,d::north_period_d_s}};
constexpr campaign::Target low[]{
    {0,Kind::peelboat,d::south_one,radius,d::south_drift_a,d::south_period_a_s},
    {1,Kind::peelboat,d::south_two,radius,d::south_drift_b,d::south_period_b_s},
    {0,Kind::peelboat,d::south_three,radius,d::south_drift_c,d::south_period_c_s},
    {1,Kind::peelboat,d::south_four,radius,d::south_drift_d,d::south_period_d_s}};
constexpr int pairSize=2;
static_assert(std::size(high)==std::size(low)&&std::size(high)%pairSize==0);

bool northern(Phase phase) {
    return phase!=Phase::south&&phase!=Phase::raceSouth&&phase!=Phase::refillSouth&&phase!=Phase::wakeSouth;
}
bool tracking(Phase phase) {
    return phase==Phase::wakeNorth||phase==Phase::wakeSouth;
}
std::span<const vec3> path(Phase phase) {
    if(phase==Phase::search)return sonars;
    if(tracking(phase))return wake;
    if(phase==Phase::deep)return last;
    return {};
}

vec3 point(Phase phase,int station) {
    const bool north=northern(phase);
    switch(phase) {
    case Phase::echoFork:return d::north_gate;
    case Phase::north:return d::north_ping;
    case Phase::south:return d::south_ping;
    case Phase::raceNorth:case Phase::raceSouth:
        return (north?high:low)[std::size_t(station*pairSize)].anchor;
    case Phase::refillNorth:return d::north_tanker;
    case Phase::refillSouth:return d::south_tanker;
    default:return path(phase)[std::size_t(station)];
    }
}

vec3 start(Phase phase,int station) {
    const bool north=northern(phase);
    if(phase==Phase::raceNorth||phase==Phase::raceSouth||
       phase==Phase::refillNorth||phase==Phase::refillSouth) {
        const bool fill=phase==Phase::refillNorth||phase==Phase::refillSouth;
        const auto cleared=fill?std::size(high):std::size_t(station*pairSize);
        if(!cleared)return north?d::north_ping:d::south_ping;
        auto at=(north?high:low)[cleared-1].anchor;
        at.y=north?d::north_attack_m:d::south_attack_m;
        return at;
    }
    if(station)return point(phase,station-1);
    switch(phase) {
    case Phase::search:return d::launch_coast;
    case Phase::echoFork:return d::split;
    case Phase::north:return d::north_gate;
    case Phase::south:return d::south_gate;
    case Phase::wakeNorth:return d::north_tanker;
    case Phase::wakeSouth:return d::south_tanker;
    case Phase::deep:return d::wake_3;
    default:return {};
    }
}

void enter(Encounter& f,Phase phase,vec3 origin,const State& jet,bool resume=false,int station=0) {
    const bool change=f.route.phase!=phase;
    const auto base=plan.anchor-origin;
    f.route={.phase=phase,.station=station,.high=northern(phase)};
    f.beatTicks=0;
    f.hud={};
    f.hud.waypoint=base+point(phase,station);
    if(phase==Phase::echoFork)f.route.alternate=base+d::south_gate;
    f.tanker=outbound::boats(f)||outbound::refill(f);
    f.juiceBox=base+(f.route.high?d::north_tanker:d::south_tanker);
    f.stock.lockTicks=0;
    f.stock.lock=0;
    for(auto& shot:f.shots)shot.active=false;
    for(const auto& scout:scouts(f)) {
        auto& v=slot(f.vessels,scout.slot);
        v=play::inflatable(scout.kind,base+scout.anchor,scout.radius);
        v.heading=std::atan2(scout.drift.x,-scout.drift.z);
    }
    if(!resume&&change) {
        emit(f,Cue::checkpoint,jet.position);
        emit(f,Cue::line,jet.position);
    }
}

void pick(Encounter& f,const State& jet,bool change,vec3 origin) {
    if(change) {
        f.route.high=!f.route.high;
        std::swap(f.route.alternate,f.hud.waypoint);
    }
    for(auto phase:{Phase::north,Phase::south}) {
        const auto delta=(plan.anchor-origin)+start(phase,0)-jet.position;
        if(std::hypot(delta.x,delta.z)<d::fork_reach_m&&std::abs(delta.y)<d::fork_height_m) {
            enter(f,phase,origin,jet);
            return;
        }
    }
}

void ping(Encounter& f,const State& jet,vec3 origin) {
    auto& leg=f.route;
    const auto phase=leg.phase;
    const bool trail=tracking(phase);
    if(trail) {
        // The sub's pressure trail sweeps across the search line.
        const auto side=nextLeg(f);
        const auto progress=float(f.beatTicks)*tick/d::wake_period_s;
        const auto lateral=glm::normalize(vec3(-side.z,0,side.x));
        f.hud.waypoint=plan.anchor-origin+point(phase,leg.station)+
            lateral*(d::wake_drift_m*std::sin(2*std::numbers::pi_v<float>*progress));
    }
    const auto delta=f.hud.waypoint-jet.position;
    const bool close=std::hypot(delta.x,delta.z)<reach(f);
    const auto height=phase==Phase::deep?d::escort_height_m:trail?d::wake_height_m:d::scan_height_m;
    const auto needed=play::ticks(trail?d::wake_hold_s:d::scan_hold_s);
    leg.tracking=close&&std::abs(delta.y)<height&&std::abs(glm::degrees(jet.bank))<=d::scan_bank_deg;
    leg.signalTicks=std::max(0,leg.signalTicks+(leg.tracking?1:-1));
    leg.signal=float(leg.signalTicks)/float(needed);
    if(leg.signalTicks<needed)return;
    if(leg.station+1<stations(phase))return enter(f,phase,origin,jet,false,leg.station+1);
    switch(phase) {
    case Phase::search:enter(f,Phase::echoFork,origin,jet);break;
    case Phase::north:enter(f,Phase::raceNorth,origin,jet);break;
    case Phase::south:enter(f,Phase::raceSouth,origin,jet);break;
    case Phase::wakeNorth:case Phase::wakeSouth:enter(f,Phase::deep,origin,jet);break;
    case Phase::deep:campaign::arrive(f,jet,origin);break;
    default:break;
    }
}

void intercept(Encounter& f,State& jet,CombatInput input,const Environment& env,const Terrain& terrain,vec3 origin) {
    if(env.noBail) {
        for(auto& shot:f.shots)shot.active=false;
        return;
    }
    campaign::defend(f,jet);
    play::fire(f,jet,input,env,terrain);
    if(f.hud.target>=0)f.hud.waypoint=f.hud.aim;
    // Let the empty hulls finish folding before reusing the two slots.
    for(const auto& scout:scouts(f))if(slot(f.vessels,scout.slot).active)return;
    const auto& leg=f.route;
    if(leg.station+1<stations(leg.phase))return enter(f,leg.phase,origin,jet,false,leg.station+1);
    if(!leg.high)f.score+=int(d::south_bonus);
    enter(f,leg.high?Phase::refillNorth:Phase::refillSouth,origin,jet);
}
} // namespace

int scoutCount() {return int(std::size(high));}
int stations(Phase phase) {
    if(phase==Phase::raceNorth||phase==Phase::raceSouth)return scoutCount()/pairSize;
    if(phase==Phase::north||phase==Phase::south)return 1;
    return int(path(phase).size());
}

std::span<const campaign::Target> scouts(const Encounter& f) {
    if(!outbound::boats(f))return {};
    const std::span<const campaign::Target> squad=f.route.high?std::span{high}:std::span{low};
    return squad.subspan(std::size_t(pairSize*f.route.station),pairSize);
}

vec3 nextLeg(const Encounter& f) {
    const auto& leg=f.route;
    if(!outbound::sonar(f)||leg.phase==Phase::echoFork)return {};
    const auto mark=point(leg.phase,leg.station);
    if(leg.station+1<stations(leg.phase))return point(leg.phase,leg.station+1)-mark;
    if(leg.phase==Phase::search)return d::north_gate-mark;
    if(leg.phase==Phase::north)return d::north_one-mark;
    if(leg.phase==Phase::south)return d::south_one-mark;
    if(leg.phase==Phase::deep)return plan.beats.front().wave.front().anchor-mark;
    return d::home_turn-mark;
}

float reach(const Encounter& f) {
    if(tracking(f.route.phase))return d::wake_range_m;
    if(f.route.phase==Phase::deep)return d::escort_range_m;
    return d::scan_range_m;
}

Encounter launch(State& jet,Phase phase,int station) {
    Encounter f;
    f.campaign=true;
    f.mission=campaign::submarine;
    f.clean=phase==Phase::search&&!station;
    f.secondsLeft=d::route_limit_s;
    const auto position=start(phase,station);
    const auto delta=point(phase,station)-position;
    jet=airStart(jet.mode,plan.anchor+position,std::atan2(delta.x,-delta.z),easy::cruise_mps,jet.jet);
    play::supply(f,jet.jet);
    enter(f,phase,{},jet,true,station);
    return f;
}

void advance(Encounter& f,State& jet,CombatInput input,const Environment& env,const Terrain& terrain) {
    const auto origin=runway::center-env.runwayCenter;
    play::inflatables(f,env,terrain);
    if(outbound::boats(f))return intercept(f,jet,input,env,terrain,origin);
    play::service(f,jet);
    if(outbound::refill(f)) {
        if(f.stock.rearm>=1)enter(f,f.route.high?Phase::wakeNorth:Phase::wakeSouth,origin,jet);
    } else if(f.route.phase==Phase::echoFork)pick(f,jet,input.lock,origin);
    else ping(f,jet,origin);
}
} // namespace sim::gulf
