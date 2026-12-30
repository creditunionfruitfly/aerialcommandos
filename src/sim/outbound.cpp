#include "outbound.hpp"
#include "campaign.hpp"
#include "encounter.hpp"
#include "ai_pilot.hpp"
#include "ai_training.hpp"
#include "coast.hpp"
#include "gulf.hpp"
#include "peel_data.hpp"
#include "needle_data.hpp"
#include "missile_data.hpp"
#include "swan_data.hpp"
#include "tide.hpp"
#include "tide_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace sim::outbound {
namespace {
using glm::vec3;
using play::emit, play::slot, play::ticks;
namespace s = swan_data;
constexpr float rad = std::numbers::pi_v<float>/180;
constexpr vec3 first[]{s::trail_bend};
constexpr vec3 chain[]{s::trail_lake,s::trail_reeds,s::trail_islands,s::trail_end};
constexpr vec3 lakes[]{s::lake_bend,s::lake_pools,s::lake_island,s::lake_turn,
                       s::lake_edge,s::lake_branch,s::lake_north};
constexpr vec3 marsh[]{s::marsh_flat,s::marsh_banks,s::marsh_curve,s::marsh_sweep,
                       s::marsh_bend,s::marsh_tip,s::marsh_echo};
constexpr vec3 skyline[]{s::city_rally,s::city_lights,s::city_bank,s::city_catch,s::city_approach};
static_assert(std::size(lakes)==std::size(marsh));

std::span<const vec3> points(Phase phase) {
    switch(phase) {
    case Phase::trail: return first;
    case Phase::tail: return chain;
    case Phase::lakes: return lakes;
    case Phase::marsh: return marsh;
    case Phase::city: return skyline;
    default: return {};
    }
}

vec3 relative(vec3 point, vec3 origin) {
    return (campaign::plan(campaign::swans).anchor-origin)+point;
}
float horizontal(vec3 d) {return std::hypot(d.x,d.z);}
float facing(vec3 delta) {return std::atan2(delta.x,-delta.z);}
float limit(float axis) {return std::clamp(axis,-1.f,1.f);}

vec3 firstFix(Phase phase) {
    switch(phase) {
    case Phase::trail: return s::route_start;
    case Phase::tail: return s::trail_bend;
    case Phase::flock: return s::flock_rally;
    case Phase::tank: return s::tank_rally;
    case Phase::fork: return s::fork_rally;
    case Phase::lakes: return s::lake_inlet;
    case Phase::marsh: return s::marsh_rise;
    case Phase::city: return s::city_rally-glm::normalize(s::city_lights-s::city_rally)*s::route_restart_m;
    default: return {};
    }
}

vec3 destination(Phase phase,int station,bool high) {
    switch(phase) {
    case Phase::flock: return s::wing_center;
    case Phase::tank: return s::route_tanker;
    case Phase::fork: return high?s::marsh_rise:s::lake_inlet;
    default: return points(phase)[std::size_t(station)];
    }
}

void spawn(Encounter& f,int index,vec3 position,float heading,vec3 origin) {
    auto& pilot=slot(f.pilots,index);
    pilot={};
    pilot.flight=airStart(Mode::easy,position,heading);
    auto& craft=slot(f.vessels,index);
    craft=play::inflatable(Kind::rindcraft,position,ai_training::drone_radius_m);
    craft.anchor=relative(s::wing_center,origin);
    craft.pilot=index;
    craft.heading=heading;
    craft.velocity=pilot.flight.velocity;
}

void enter(Encounter& f,Phase phase,const State& jet,vec3 origin,bool resume,int station=0) {
    const bool high=phase!=Phase::lakes&&(phase!=Phase::city||f.route.high);
    f.route={.phase=phase,.station=station,.high=high};
    f.beatTicks=0;
    f.hud={};
    f.stock.lock=0;
    f.stock.lockTicks=0;
    f.hud.waypoint=relative(destination(phase,station,high),origin);
    f.tanker=phase==Phase::tank||phase==Phase::flock;
    if(pursuit(f)) {
        if(resume)spawn(f,0,jet.position+forward(jet.heading,0)*s::trail_lead_m,jet.heading,origin);
        f.hud.waypoint=f.vessels.front().position;
    } else if(phase==Phase::flock) {
        // The caller stays where it flew. Its wingmates join over the
        // lake, with no damage or firing outside the intercept.
        for(int i=resume?0:1;i<play::count(f.pilots);++i) {
            const vec3 offset=s::wing_spacing*float(i-1);
            spawn(f,i,relative(s::wing_center+offset,origin),s::wing_heading_deg*rad,origin);
        }
    } else if(phase==Phase::tank||phase==Phase::fork) {
        for(auto& shot:f.shots)shot.active=false;
        if(phase==Phase::fork)f.route.alternate=relative(s::lake_inlet,origin);
    }
    if(!resume) {
        emit(f,Cue::checkpoint,jet.position);
        emit(f,Cue::line,jet.position);
    }
}

bool reception(Encounter& f,bool tuned,float seconds) {
    auto& route=f.route;
    route.tracking=tuned;
    if(!tuned)route.signalTicks=0;
    else if(route.signalTicks<ticks(seconds))++route.signalTicks;
    route.signal=float(route.signalTicks)/float(ticks(seconds));
    return route.signalTicks==ticks(seconds);
}

void station(Encounter& f,const State& jet,vec3 origin) {
    auto& route=f.route;
    if(route.station+1<stations(f)) {
        ++route.station;
        route.signalTicks=0;
        route.signal=0;
        route.tracking=route.heard=false;
        if(!pursuit(f))f.hud.waypoint=relative(destination(route.phase,route.station,route.high),origin);
        return;
    }
    switch(route.phase) {
    case Phase::trail: enter(f,Phase::tail,jet,origin,false);break;
    case Phase::tail: enter(f,Phase::flock,jet,origin,false);break;
    case Phase::lakes: case Phase::marsh: enter(f,Phase::city,jet,origin,false);break;
    case Phase::city: campaign::arrive(f,jet,origin);break;
    default:break;
    }
}

void chase(Encounter& f,const State& jet,vec3 origin,const Environment& env) {
    auto& route=f.route;
    auto& craft=f.vessels.front();
    auto& pilot=f.pilots.front().flight;
    const auto waypoint=relative(destination(route.phase,route.station,route.high),origin);
    const auto toBend=waypoint-pilot.position;
    const float turn=std::remainder(facing(toBend)-pilot.heading,2*std::numbers::pi_v<float>);
    const float climb=std::atan2(toBend.y,ai_pilot::altitude_lookahead_m);
    const float gap=glm::distance(jet.position,pilot.position);
    // Match the player's pace with the same Easy throttle limits as a
    // piloted aircraft. A lost caller circles its bend until reacquired.
    const float delta=(s::trail_lead_m-gap)*s::trail_spacing;
    const float span=delta>0?easy::boost_mps-easy::cruise_mps:easy::cruise_mps-easy::slow_mps;
    const Input controls{
        .pitch=std::clamp(climb/(ai_pilot::climb_error_deg*rad),-ai_pilot::max_climb_input,ai_pilot::max_climb_input),
        .roll=limit(turn/(ai_pilot::turn_error_deg*rad)),
        .throttle=limit(delta/span)};
    step(pilot,controls,env);
    craft.position=pilot.position;
    craft.velocity=pilot.velocity;
    craft.heading=pilot.heading;
    craft.pitch=pilot.pitch;
    craft.bank=pilot.bank;
    f.hud.waypoint=craft.position;
    const auto toward=craft.position-jet.position;
    const bool aligned=gap<s::trail_capture_m && glm::dot(toward,forward(jet.heading,jet.pitch))>
                       glm::length(toward)*std::cos(s::trail_arc_deg*rad);
    if(reception(f,aligned,s::trail_listen_s))route.heard=true;
    if(gap>s::trail_lost_m)route.heard=false;
    if(route.heard&&horizontal(toBend)<s::trail_turn_m)station(f,jet,origin);
}

void combatFlight(Encounter& f,State& jet,CombatInput input,vec3 origin,const Environment& env,const Terrain& terrain) {
    play::pilots(f,jet,env,terrain);
    play::inflatables(f,env,terrain);
    play::fire(f,jet,input,env,terrain);
    if(f.hud.target>=0)f.hud.waypoint=f.hud.aim;
    if(f.popped<play::count(f.pilots))return;
    const bool topped=f.stock.missiles==int(missile_data::carried)&&jet.juice==0;
    enter(f,topped?Phase::fork:Phase::tank,jet,origin,false);
}

void choose(Encounter& f,const State& jet,vec3 origin,bool switchTarget) {
    auto& route=f.route;
    if(switchTarget) {
        route.high=!route.high;
        std::swap(f.hud.waypoint,route.alternate);
    }
    // The selector moves the compass. Either physical track works, even
    // when the pilot never touches target select.
    for(const auto phase:{Phase::lakes,Phase::marsh}) {
        const auto delta=relative(firstFix(phase),origin)-jet.position;
        if(horizontal(delta)<s::route_choice_m&&std::abs(delta.y)<s::route_choice_height_m) {
            enter(f,phase,jet,origin,false);
            return;
        }
    }
}

void listen(Encounter& f,const State& jet,vec3 origin) {
    const auto delta=f.hud.waypoint-jet.position;
    const float range=horizontal(delta);
    const bool final=f.route.phase==Phase::city&&f.route.station+1==stations(f);
    const float height=final?s::route_entry_height_m:
                       f.route.phase==Phase::marsh?s::marsh_height_m:s::route_height_m;
    const float look=glm::dot(delta,forward(jet.heading,0));
    const bool pointing=look>range*std::cos(s::route_arc_deg*rad);
    const bool close=std::abs(delta.y)<height&&range<listeningRadius(f);
    const bool tuned=close&&(pointing||range<s::route_bonus_m);
    if(!reception(f,tuned,s::route_echo_s))return;
    if(centered(jet,f))
        f.score+=int(f.route.phase==Phase::lakes?s::lake_bonus_points:s::route_bonus_points);
    station(f,jet,origin);
}
} // namespace

bool guided(const Encounter& f) {
    return active(f)||(f.mission==campaign::barges&&f.route.phase==Phase::arrived);
}

float duration(int mission) {
    if(mission==campaign::submarine)return peel_data::route_limit_s;
    if(mission==campaign::precision)return needle_data::route_limit_s;
    return mission==campaign::barges?tide_data::route_limit_s:s::route_limit_s;
}

std::string_view line(const Encounter& f) {
    namespace cue=campaign::swanRadio;
    switch(f.route.phase) {
    case Phase::trail: return cue::trail;
    case Phase::tail: return cue::tail;
    case Phase::flock: return cue::flock;
    case Phase::tank: return cue::tank;
    case Phase::fork: return cue::fork;
    case Phase::lakes: return cue::lakes;
    case Phase::marsh: return cue::marsh;
    case Phase::city: return cue::city;
    case Phase::outer: return campaign::tideRadio::outer;
    case Phase::rack: return campaign::tideRadio::rack;
    case Phase::wide: return campaign::tideRadio::wide;
    case Phase::form: return campaign::needleRadio::form;
    case Phase::bank: return campaign::needleRadio::bank;
    case Phase::display: return campaign::needleRadio::display;
    case Phase::highPass: return campaign::needleRadio::high;
    case Phase::lowPass: return campaign::needleRadio::low;
    case Phase::join: return campaign::needleRadio::join;
    case Phase::trim: return campaign::needleRadio::trim;
    case Phase::search: return campaign::peelRadio::sonar;
    case Phase::echoFork: return campaign::peelRadio::fork;
    case Phase::north: return campaign::peelRadio::north;
    case Phase::south: return campaign::peelRadio::south;
    case Phase::raceNorth: case Phase::raceSouth: return campaign::peelRadio::boats;
    case Phase::refillNorth: case Phase::refillSouth: return campaign::peelRadio::refill;
    case Phase::wakeNorth: case Phase::wakeSouth: return campaign::peelRadio::wake;
    case Phase::deep: return campaign::peelRadio::deep;
    default: return {};
    }
}
int stations(const Encounter& f) {
    if(f.mission==campaign::submarine)return gulf::stations(f.route.phase);
    if(f.mission==campaign::precision)return coast::stations(f.route.phase);
    return f.mission==campaign::barges?tide::stations(f.route.phase):int(points(f.route.phase).size());
}

float listeningRadius(const Encounter& f) {
    return f.route.phase==Phase::city&&f.route.station+1==stations(f)?s::route_entry_m:s::route_capture_m;
}

bool centered(const State& jet,const Encounter& f) {
    const auto d=f.hud.waypoint-jet.position;
    const float cross=d.x*std::cos(jet.heading)+d.z*std::sin(jet.heading);
    return std::abs(cross)<s::route_bonus_m&&std::abs(d.y)<s::route_bonus_height_m;
}

vec3 nextLeg(const Encounter& f) {
    if(f.mission==campaign::submarine)return gulf::nextLeg(f);
    if(f.mission==campaign::precision)return coast::nextLeg(f);
    if(f.mission==campaign::barges)return tide::nextLeg(f);
    const auto path=points(f.route.phase);
    if(path.empty()||pursuit(f))return {};
    const auto next=f.route.station+1;
    const auto end=next<int(path.size())?slot(path,next):
        f.route.phase==Phase::city?vec3{}:s::city_rally;
    return end-slot(path,f.route.station);
}

bool valid(int mission,int section,int station) {
    if(!section)return station==0;
    if(section<0||station<0||section>int(Phase::deep))return false;
    const auto phase=Phase(section);
    if(phase==Phase::arrived)return mission>=campaign::swans&&mission<=campaign::submarine&&!station;
    if(mission==campaign::swans&&phase<Phase::arrived)
        return station<std::max(1,int(points(phase).size()));
    if(mission==campaign::submarine&&phase>=Phase::search)
        return station<std::max(1,gulf::stations(phase));
    if(mission==campaign::precision&&phase>=Phase::form&&phase<=Phase::trim)
        return station<std::max(1,coast::stations(phase));
    if(mission==campaign::barges&&phase>=Phase::sweep&&phase<=Phase::bay)
        return station<std::max(1,tide::stations(phase));
    return false;
}

Encounter launch(State& jet,int mission,Phase phase,int stationIndex) {
    if(phase==Phase::none) {
        switch(mission) {
        case campaign::swans:phase=Phase::trail;break;
        case campaign::barges:phase=Phase::sweep;break;
        case campaign::precision:phase=Phase::form;break;
        case campaign::submarine:phase=Phase::search;break;
        default:return campaign::launch(jet,mission);
        }
    }
    if(!valid(mission,int(phase),stationIndex))return campaign::launch(jet,mission);
    if(phase==Phase::arrived) {
        auto f=campaign::launch(jet,mission);
        f.route.phase=phase;
        f.secondsLeft=duration(mission);
        f.clean=false;
        return f;
    }
    if(mission==campaign::precision)return coast::launch(jet,phase,stationIndex);
    if(mission==campaign::submarine)return gulf::launch(jet,phase,stationIndex);
    if(mission==campaign::barges)return tide::launch(jet,phase,stationIndex);
    Encounter f;
    f.mission=campaign::swans;
    f.campaign=true;
    f.clean=phase==Phase::trail;
    f.secondsLeft=s::route_limit_s;
    f.juiceBox=relative(s::route_tanker,{});
    const auto sequence=points(phase);
    const auto pos=stationIndex?slot(sequence,stationIndex-1):firstFix(phase);
    const auto aim=destination(phase,stationIndex,true);
    jet=airStart(jet.mode,relative(pos,{}),facing(aim-pos),easy::cruise_mps,jet.jet);
    play::supply(f,jet.jet);
    enter(f,phase,jet,{},true,stationIndex);
    return f;
}

void advance(Encounter& f,State& jet,CombatInput input,const Environment& env,const Terrain& terrain) {
    const auto before=f.route.phase;
    const auto origin=runway::center-env.runwayCenter;
    ++f.beatTicks;
    const auto limit=duration(f.mission);
    f.secondsLeft=std::max(0.f,limit-float(f.ticks)*tick);
    if(jet.bounced||jet.body.guard>0)f.clean=false;
    if(jet.bailed||f.ticks>=std::uint64_t(ticks(limit))||campaign::margin(f,jet.position+origin)<0) {
        f.result=Result::lost;
        f.reason=jet.bailed?(jet.juice>=1?Reason::juiced:Reason::splash):
                 f.secondsLeft<=0?Reason::timeout:Reason::leftCourse;
        emit(f,Cue::failed,jet.position,int(f.reason));
    } else if(f.mission==campaign::barges)tide::advance(f,jet,input,env,terrain);
    else if(f.mission==campaign::precision)coast::advance(f,jet,input.lock,origin);
    else if(f.mission==campaign::submarine)gulf::advance(f,jet,input,env,terrain);
    else if(pursuit(f))chase(f,jet,origin,env);
    else if(patrol(f)) {
        if(!env.noBail)combatFlight(f,jet,input,origin,env,terrain);
        else {
            for(auto& shot:f.shots)shot.active=false;
            f.stock.lock=0;
            f.stock.lockTicks=0;
            f.hud.incoming=false;
        }
    } else {
        play::inflatables(f,env,terrain);
        play::service(f,jet);
        if(f.route.phase==Phase::tank) {
            f.hud.waypoint=f.juiceBox;
            if(f.stock.rearm>=1)enter(f,Phase::fork,jet,origin,false);
        } else if(f.route.phase==Phase::fork)choose(f,jet,origin,input.lock);
        else listen(f,jet,origin);
    }
    const bool display=f.mission==campaign::precision||(f.mission==campaign::submarine&&!boats(f));
    play::bottle(f,jet,input.order||before!=f.route.phase||env.noBail||display);
}
} // namespace sim::outbound
