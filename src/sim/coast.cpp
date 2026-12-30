#include "coast.hpp"
#include "encounter.hpp"
#include "air_data.hpp"
#include "guidance_data.hpp"
#include "needle_data.hpp"
#include <algorithm>
#include <cmath>

namespace sim::coast {
namespace {
using glm::vec3;
using play::emit, play::slot;
namespace d=needle_data;
constexpr auto last=campaign::plan(campaign::precision).beats.front().checkpoint;
constexpr vec3 form[]{d::coast_join};
constexpr vec3 bank[]{d::coast_wing,d::coast_split};
constexpr vec3 high[]{d::coast_rise,d::coast_spire,d::coast_delta,d::coast_key,d::coast_meet};
constexpr vec3 low[]{d::coast_cut,d::coast_weave,d::coast_shelf,d::coast_outside,d::coast_meet};
constexpr vec3 join[]{d::coast_tip,d::coast_swing,d::coast_gulf,d::coast_west,d::coast_sun,
                      d::coast_curl,d::coast_level,d::coast_align};
constexpr vec3 trim[]{d::coast_guide,d::coast_lower,d::coast_hold,last};

std::span<const vec3> course(Phase phase) {
    switch(phase) {
    case Phase::form:return form;
    case Phase::bank:return bank;
    case Phase::highPass:return high;
    case Phase::lowPass:return low;
    case Phase::join:return join;
    case Phase::trim:return trim;
    default:return {};
    }
}
vec3 bearing(vec3 offset) {
    return campaign::courseVector(campaign::precision,offset);
}
vec3 local(vec3 offset,vec3 origin) {
    return (campaign::plan(campaign::precision).anchor-origin)+bearing(offset);
}
vec3 start(Phase phase,int station) {
    if(station>0)return course(phase)[std::size_t(station-1)];
    switch(phase) {
    case Phase::form:return d::coast_lift;
    case Phase::bank:return d::coast_join;
    case Phase::display:return d::coast_split;
    case Phase::highPass:return d::coast_bay;
    case Phase::lowPass:return d::coast_bend;
    case Phase::join:return d::coast_meet;
    case Phase::trim:return d::coast_align;
    default:return {};
    }
}
vec3 destination(Phase phase,int station) {
    return phase==Phase::display?d::coast_bay:course(phase)[std::size_t(station)];
}

void enter(Encounter& f,Phase phase,vec3 origin,const State& jet,bool resume=false,int station=0) {
    f.route={.phase=phase,.station=station,.high=phase!=Phase::lowPass};
    f.hud.waypoint=local(destination(phase,station),origin);
    if(phase==Phase::display)f.route.alternate=local(d::coast_bend,origin);
    if(!resume) {
        emit(f,Cue::checkpoint,jet.position);
        emit(f,Cue::line,jet.position);
    }
}

// Follow the compass until the pilot has flown more than halfway down
// the other line and is pointing through that opening. The two legs have
// different lengths, so distance to the nearer gate alone is misleading.
vec3 guidePoint(const Encounter& f,const State& jet,vec3 origin) {
    if(f.route.phase!=Phase::display)return f.hud.waypoint;
    const auto toGate=f.route.alternate-jet.position;
    const auto fromFork=jet.position-local(d::coast_split,origin);
    const auto ahead=forward(jet.heading,0);
    const vec3 right(-ahead.z,0,ahead.x);
    const bool pastHalf=std::hypot(toGate.x,toGate.z)<std::hypot(fromFork.x,fromFork.z);
    const bool aligned=glm::dot(toGate,ahead)>0&&std::abs(glm::dot(toGate,right))<d::gate_radius_m;
    return pastHalf&&aligned?f.route.alternate:f.hud.waypoint;
}

// The lead keeps a loose wing position through the arcs. Satsuma banks
// into a bounded acceleration, sees the new course before the pilot, and
// returns to the channel centerline for the last descent.
void fly(Encounter& f,const State& jet,vec3 origin) {
    auto& wing=f.vessels.front();
    const auto point=guidePoint(f,jet,origin);
    const auto where=jet.position;
    const vec3 aim(point.x-where.x,0,point.z-where.z);
    const auto heading=glm::length(aim)>0?glm::normalize(aim):forward(jet.heading,0);
    const auto courseAxis=bearing({0,0,-1});
    const auto toCenter=local({},origin)-where;
    const auto position=f.route.phase==Phase::trim?
        toCenter+courseAxis*(d::lead_m-glm::dot(toCenter,courseAxis)):heading*d::lead_m;
    // Flight just advanced, so compare both poses at the previous tick.
    // This avoids arriving one frame ahead of the straight chase.
    auto error=where-jet.velocity*tick+position-wing.position;
    error.y=point.y-wing.position.y;
    const float response=d::wing_response_s;
    auto velocity=jet.velocity+error/response;
    velocity.y=std::clamp(error.y/response,-d::wing_climb_mps,d::wing_climb_mps);
    auto acceleration=(velocity-wing.velocity)/response;
    const auto load=glm::length(acceleration);
    if(load>d::wing_accel_mps2)acceleration*=d::wing_accel_mps2/load;
    const float lateral=acceleration.x*std::cos(wing.heading)+acceleration.z*std::sin(wing.heading);
    const float limit=glm::radians(d::wing_bank_deg),step=glm::radians(d::wing_bank_rate_dps)*tick;
    const float target=std::clamp(std::atan2(lateral,air_data::gravity_mps2),-limit,limit);
    wing.bank+=std::clamp(target-wing.bank,-step,step);
    wing.velocity+=acceleration*tick;
    const auto speed=glm::length(wing.velocity);
    if(speed>0)wing.velocity*=std::clamp(speed,jet.speed-d::wing_speed_band_mps,jet.speed+d::wing_speed_band_mps)/speed;
    wing.position+=wing.velocity*tick;
    wing.heading=std::atan2(wing.velocity.x,-wing.velocity.z);
    wing.pitch=std::atan2(wing.velocity.y,std::hypot(wing.velocity.x,wing.velocity.z));
}

void display(Encounter& f,const State& jet,vec3 origin) {
    for(auto phase:{Phase::highPass,Phase::lowPass}) {
        const auto delta=local(start(phase,0),origin)-jet.position;
        if(std::hypot(delta.x,delta.z)<d::gate_radius_m&&std::abs(delta.y)<d::gate_height_m) {
            enter(f,phase,origin,jet);
            return;
        }
    }
}

void award(Encounter& f,const State& jet,vec3 delta) {
    auto& leg=f.route;
    if(leg.heard)return;
    const auto to=std::atan2(delta.x,-delta.z)-jet.heading;
    const auto lead=f.vessels.front().position-jet.position;
    const auto opening=std::cos(glm::radians(d::wing_bearing_deg));
    const bool onWing=glm::dot(lead,forward(jet.heading,0))>=opening*glm::length(lead)&&
                      std::abs(lead.y)<d::wing_height_m;
    const bool right=std::sin(to)*jet.bank>0;
    const bool turning=bankBonus(f);
    const float angle=std::abs(glm::degrees(jet.bank));
    leg.tracking=turning?(right&&angle>=d::wing_turn_deg):
        (angle<=guidance_data::bank_level_deg&&std::cos(to)>opening&&onWing);
    const auto need=play::ticks(turning?d::wing_turn_s:d::wing_hold_s);
    leg.signalTicks=std::max(0,leg.signalTicks+(leg.tracking?1:-1));
    leg.signal=float(leg.signalTicks)/float(need);
    if(leg.signalTicks>=need) {
        leg.heard=true;
        f.score+=points(f);
    }
}
} // namespace

int stations(Phase phase) {return int(course(phase).size());}

Approach approach(const State& jet,const Encounter& f) {
    // Look ahead along the descending centerline. Chasing a point
    // directly below would reverse the indicated bank at each marker.
    const auto to=f.hud.waypoint-jet.position;
    const auto ahead=bearing({0,0,-1}),right=bearing({1,0,0});
    const auto cross=glm::dot(right,to);
    const auto remaining=glm::dot(ahead,to)+slot(trim,f.route.station).z;
    const auto aim=ahead*d::approach_look_m+right*cross;
    const auto closing=std::max(easy::slow_mps,glm::dot(jet.velocity,ahead));
    return {std::atan2(aim.x,-aim.z),remaining,cross-glm::dot(right,jet.velocity)*remaining/closing};
}

float sensitivity(const State& jet,const Encounter& f) {
    if(jet.mode!=Mode::easy||f.route.phase!=Phase::trim)return 1;
    const auto a=approach(jet,f);
    const auto error=std::abs(std::remainder(glm::degrees(a.bearing-jet.heading),360.f));
    // Fade manual roll sensitivity over distance at both ends of the
    // descent. A recovery turn retains the normal roll authority.
    const auto entry=d::coast_align.z+d::gate_radius_m-a.remaining;
    const auto exit=a.remaining-last.z-d::approach_radius_m;
    const auto ramp=glm::smoothstep(0.f,d::fine_ramp_m,std::min(entry,exit));
    const auto steer=glm::smoothstep(d::fine_release_deg,d::full_turn_deg,error);
    return std::lerp(1.f,d::fine_bank_deg/easy::bank_limit_deg,ramp*(1-steer));
}

Input controls(const State& jet,const Encounter& f,Input raw) {
    if(raw.roll!=0)raw.roll*=sensitivity(jet,f);
    return raw;
}

vec3 nextLeg(const Encounter& f) {
    const auto phase=f.route.phase;
    const auto path=course(phase);
    if(path.empty())return {};
    const auto index=f.route.station;
    const auto next=index+1<stations(phase)?slot(path,index+1):
        phase==Phase::form?d::coast_wing:phase==Phase::bank?d::coast_bay:
        phase==Phase::join?d::coast_guide:phase==Phase::trim?
            campaign::plan(campaign::precision).beats.front().gates.front().at:d::coast_tip;
    return bearing(next-slot(path,index));
}

bool bankBonus(const Encounter& f) {
    const auto phase=f.route.phase;
    return phase==Phase::bank||(phase==Phase::join&&f.route.station%2==0);
}
int points(const Encounter& f) {
    return int(f.route.phase==Phase::lowPass?d::weave_points:d::wing_points);
}

Encounter launch(State& jet,Phase phase,int station) {
    Encounter f;
    f.mission=campaign::precision;
    f.campaign=true;
    f.clean=phase==Phase::form;
    f.secondsLeft=d::route_limit_s;
    const auto pos=start(phase,station);
    const auto direction=bearing(destination(phase,station)-pos);
    jet=airStart(jet.mode,local(pos,{}),std::atan2(direction.x,-direction.z),easy::cruise_mps,jet.jet);
    const auto ahead=forward(jet.heading,0);
    auto& wing=f.vessels.front();
    wing=play::inflatable(Kind::guide,jet.position+ahead*d::lead_m,d::guide_radius_m,true);
    wing.velocity=jet.velocity;
    wing.heading=jet.heading;
    enter(f,phase,{},jet,true,station);
    return f;
}

void advance(Encounter& f,const State& jet,bool change,vec3 origin) {
    const auto phase=f.route.phase;
    if(phase==Phase::display&&change) {
        f.route.high=!f.route.high;
        std::swap(f.route.alternate,f.hud.waypoint);
    }
    fly(f,jet,origin);
    if(phase==Phase::display)return display(f,jet,origin);
    const auto delta=f.hud.waypoint-jet.position;
    award(f,jet,delta);
    const bool trimPass=phase==Phase::trim,lowPass=phase==Phase::lowPass;
    const float reach=trimPass?d::approach_radius_m:lowPass?d::weave_radius_m:d::gate_radius_m;
    const float height=trimPass?d::approach_height_m:lowPass?d::weave_height_m:d::gate_height_m;
    if(std::hypot(delta.x,delta.z)>reach||std::abs(delta.y)>height) {
        // A missed descent check must lead to a safe aligned retry,
        // never an invitation to reverse the run near the main span.
        if(trimPass&&glm::dot(delta,bearing({0,0,-1}))<0) {
            f.result=Result::lost;
            f.reason=Reason::missedGate;
            emit(f,Cue::failed,jet.position,int(f.reason));
        }
        return;
    }
    const auto next=f.route.station+1;
    if(next<stations(phase))return enter(f,phase,origin,jet,true,next);
    switch(phase) {
    case Phase::form:enter(f,Phase::bank,origin,jet);break;
    case Phase::bank:enter(f,Phase::display,origin,jet);break;
    case Phase::highPass:case Phase::lowPass:enter(f,Phase::join,origin,jet);break;
    case Phase::join:enter(f,Phase::trim,origin,jet);break;
    case Phase::trim:campaign::arrive(f,jet,origin);break;
    default:break;
    }
}
} // namespace sim::coast
