#include "tide.hpp"
#include "encounter.hpp"
#include "tide_data.hpp"
#include <algorithm>
#include <cmath>

namespace sim::tide {
namespace {
using glm::vec3;
using play::emit, play::slot;
namespace d=tide_data;
constexpr auto radius=campaign::plan(campaign::barges).beats[0].wave[0].radius;
constexpr campaign::Target pair[]{
    {0,Kind::barge,d::outer_lead,radius,d::outer_drift,d::outer_period_s},
    {1,Kind::barge,d::outer_tail,radius,d::tail_drift,d::tail_period_s}};
constexpr campaign::Target single[]{
    {2,Kind::barge,d::outer_turn,radius,d::turn_drift,d::turn_period_s}};
constexpr campaign::Target second[]{
    {0,Kind::barge,d::line_lead,radius,d::line_drift,d::line_period_s},
    {1,Kind::barge,d::line_tail,radius,d::last_drift,d::last_period_s}};
constexpr vec3 sweep[]{d::sweep_shore,d::sweep_sea,d::sweep_wake};
constexpr vec3 turn[]{d::wide_end,d::line_lead};
constexpr vec3 inlet[]{d::inlet_barrier,d::inlet_spit,d::inlet_port,d::inlet_cross};
constexpr vec3 bay[]{d::bay_shoals,d::bay_head,d::bay_bend,d::bay_turn,d::bay_join,d::bay_final};

std::span<const vec3> fixes(Phase phase) {
    switch(phase) {
    case Phase::sweep:return sweep;
    case Phase::wide:return turn;
    case Phase::inlet:return inlet;
    case Phase::bay:return bay;
    default:return {};
    }
}
vec3 local(vec3 point,vec3 origin) {
    return (campaign::plan(campaign::barges).anchor-origin)+point;
}
vec3 start(Phase phase,int station) {
    if(station>0)return fixes(phase)[std::size_t(station-1)];
    switch(phase) {
    case Phase::sweep:return d::sweep_start;
    case Phase::outer:return d::sweep_wake;
    case Phase::breakAway:return d::turn_start;
    case Phase::rack:return d::tanker_start;
    case Phase::lines:return d::route_tanker;
    case Phase::wide:return d::wide_gate;
    case Phase::tight:return d::tight_gate;
    case Phase::inlet:return d::inlet_start;
    case Phase::bay:return d::inlet_cross;
    default:return {};
    }
}
vec3 destination(Phase phase,int station) {
    switch(phase) {
    case Phase::outer:return d::outer_lead;
    case Phase::breakAway:return d::outer_turn;
    case Phase::rack:return d::route_tanker;
    case Phase::lines:return d::wide_gate;
    case Phase::tight:return d::line_lead;
    default:return fixes(phase)[std::size_t(station)];
    }
}

void enter(Encounter& f,Phase phase,vec3 origin,const State& jet,bool resume=false,int station=0) {
    // Keep an already drifting convoy on the same sine phase when it is
    // identified. Only a newly spawned group needs a fresh clock.
    if(resume||!(phase==Phase::outer||phase==Phase::wide||phase==Phase::tight))f.beatTicks=0;
    const bool wide=phase==Phase::lines||phase==Phase::wide||(phase!=Phase::tight&&f.route.high);
    f.route={.phase=phase,.station=station,.high=wide};
    f.hud={};
    f.hud.waypoint=local(destination(phase,station),origin);
    if(phase==Phase::lines)f.route.alternate=local(d::tight_gate,origin);
    f.tanker=phase!=Phase::sweep;
    f.juiceBox=local(outbound::coastal(f)?d::inlet_barrier:d::route_tanker,origin);
    if(!outbound::delivery(f))for(auto& shot:f.shots)shot.active=false;
    for(const auto& hull:convoy(f)) {
        auto& v=slot(f.vessels,hull.slot);
        if(!v.active||v.flat) {
            v=play::inflatable(hull.kind,local(hull.anchor,origin),hull.radius);
            v.heading=std::atan2(hull.drift.x,-hull.drift.z);
        }
        v.hidden=(phase==Phase::sweep&&station+1<stations(phase))||phase==Phase::lines;
    }
    if(!resume) {
        emit(f,Cue::checkpoint,jet.position);
        if(!outbound::line(f).empty())emit(f,Cue::line,jet.position);
    }
}

void choose(Encounter& f,const State& jet,vec3 origin,bool change) {
    if(change) {
        f.route.high=!f.route.high;
        std::swap(f.route.alternate,f.hud.waypoint);
    }
    // These are two ways to attack the same two decks. The outer arc
    // lines them up. The shortcut needs a left turn between deliveries.
    for(auto phase:{Phase::wide,Phase::tight}) {
        const auto dxy=local(start(phase,0),origin)-jet.position;
        if(std::hypot(dxy.x,dxy.z)<d::line_radius_m&&std::abs(dxy.y)<d::line_height_m) {
            enter(f,phase,origin,jet);
            return;
        }
    }
}

void cross(Encounter& f,const State& jet,vec3 origin) {
    auto& route=f.route;
    const auto phase=route.phase;
    const auto delta=f.hud.waypoint-jet.position;
    const float range=std::hypot(delta.x,delta.z);
    if(phase==Phase::sweep) {
        // Consecutive offshore bearings triangulate the two moving wakes.
        // Climb for a larger footprint or fly closer to the survey center.
        if(route.station+1==stations(phase)) {
            for(const auto& hull:pair)slot(f.vessels,hull.slot).hidden=false;
        }
        const float reach=std::min(d::sweep_max_m,jet.position.y*d::sweep_reach);
        if(jet.position.y<d::sweep_floor_m||range>reach)return;
    } else if(topUp(f))return;
    else if(range>d::bay_radius_m||std::abs(delta.y)>d::bay_height_m)return;
    if(route.station+1<stations(phase)) {
        ++route.station;
        f.hud.waypoint=local(destination(phase,route.station),origin);
        return;
    }
    switch(phase) {
    case Phase::sweep:enter(f,Phase::outer,origin,jet);break;
    case Phase::inlet:enter(f,Phase::bay,origin,jet);break;
    case Phase::bay:campaign::arrive(f,jet,origin);break;
    default:break;
    }
}

void drops(Encounter& f,State& jet,CombatInput input,vec3 origin,const Environment& env,const Terrain& terrain) {
    if(env.noBail) {
        for(auto& shot:f.shots)shot.active=false;
        return;
    }
    play::fire(f,jet,input,env,terrain);
    campaign::releaseGuide(f,jet);
    if(f.hud.target>=0)f.hud.waypoint=f.hud.aim;
    for(const auto& hull:convoy(f))if(!slot(f.vessels,hull.slot).flat)return;
    if(f.route.phase==Phase::outer)enter(f,Phase::breakAway,origin,jet);
    else if(f.route.phase==Phase::breakAway)enter(f,Phase::rack,origin,jet);
    else {
        if(f.route.phase==Phase::tight)f.score+=int(d::line_bonus);
        enter(f,Phase::inlet,origin,jet);
    }
}
} // namespace

int stations(Phase phase) {return int(fixes(phase).size());}

std::span<const campaign::Target> convoy(const Encounter& f) {
    switch(f.route.phase) {
    case Phase::sweep:case Phase::outer:return pair;
    case Phase::breakAway:return single;
    case Phase::lines:case Phase::wide:case Phase::tight:return second;
    default:return {};
    }
}

vec3 nextLeg(const Encounter& f) {
    const auto phase=f.route.phase;
    const auto path=fixes(phase);
    if(path.empty())return {};
    const auto next=f.route.station+1;
    const auto end=next<stations(phase)?slot(path,next):
        phase==Phase::sweep?d::outer_lead:phase==Phase::inlet?d::bay_shoals:
        phase==Phase::bay?campaign::plan(campaign::barges).beats[0].wave[0].anchor:d::line_tail;
    return end-slot(path,f.route.station);
}

bool topUp(const Encounter& f) {
    // The approach to the channel doubles as a second rendezvous. Stop
    // for a refill only when fewer oranges than decks remain.
    if(f.route.phase!=Phase::inlet||f.route.station!=0)return false;
    int decks=0;
    for(const auto& beat:campaign::plan(campaign::barges).beats)decks+=int(beat.wave.size());
    return f.stock.oranges<decks;
}

Encounter launch(State& jet,Phase phase,int station) {
    Encounter f;
    f.mission=campaign::barges;
    f.campaign=true;
    f.clean=phase==Phase::sweep&&!station;
    f.secondsLeft=d::route_limit_s;
    auto pos=start(phase,station);
    const auto target=destination(phase,station);
    // A checkpoint immediately after either rendezvous uses the prior
    // marker as its start. Spawn alongside, clear of the departing turn.
    if(phase==Phase::lines||(phase==Phase::inlet&&station==1))
        pos=serviceLane(pos,std::atan2(target.x-pos.x,pos.z-target.z));
    const auto aim=target-pos;
    jet=airStart(jet.mode,local(pos,{}),std::atan2(aim.x,-aim.z),easy::cruise_mps,jet.jet);
    play::supply(f,jet.jet);
    enter(f,phase,{},jet,true,station);
    return f;
}

void advance(Encounter& f,State& jet,CombatInput input,const Environment& env,const Terrain& terrain) {
    const auto origin=runway::center-env.runwayCenter;
    play::inflatables(f,env,terrain);
    if(f.route.phase==Phase::sweep&&f.route.station+1==stations(Phase::sweep)) {
        const auto& lead=f.vessels.front();
        f.hud.waypoint=lead.position+d::sweep_wake-d::outer_lead;
        f.hud.waypoint.y=d::sweep_wake.y;
    }
    if(outbound::delivery(f))return drops(f,jet,input,origin,env,terrain);
    play::service(f,jet);
    if(f.route.phase==Phase::rack) {
        if(f.stock.rearm>=1)enter(f,Phase::lines,origin,jet);
    } else if(f.route.phase==Phase::lines)choose(f,jet,origin,input.lock);
    else cross(f,jet,origin);
}
} // namespace sim::tide
