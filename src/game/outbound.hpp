#pragma once
#include "game/guidance.hpp"
#include "sim/coast.hpp"
#include "sim/gulf.hpp"
#include "sim/outbound.hpp"
#include "sim/tide.hpp"
#include "air_data.hpp"
#include "flares_data.hpp"
#include "needle_data.hpp"
#include "peel_data.hpp"
#include "swan_data.hpp"
#include <numbers>

namespace game {
// Cockpit advice goes one way. Both a replay pilot and the HUD see the
// same compass, pursuit contact and release cues.
struct RouteGuide {
    enum class Turn { hold, left, right, level, bank };
    enum class Task { follow, regain, track, lock, launch, gun, wait, rearm, stay, choose, listen, align,
                      sweep,coast,lineUp,drop,fall,extend,formation,bank,trim,ping,flare };
    Turn turn{};
    Task task{};
    Guidance::Height height{};
    glm::vec3 mark{};
    float bearing{},angle{},distance{},altitude{},progress{},nextAngle{};
    bool supply{},preview{},centered{},power{},slow{},fine{},canSwitch{};
};

inline void shippingGuide(RouteGuide& cue,const sim::State& jet,const sim::Encounter& f) {
    using Task=RouteGuide::Task;
    using Phase=sim::outbound::Phase;
    namespace d=tide_data;
    const auto phase=f.route.phase;
    if(phase==Phase::sweep)cue.task=Task::sweep;
    else if(phase==Phase::lines)cue.task=Task::choose;
    else if(phase==Phase::rack||sim::tide::topUp(f))cue.supply=true;
    else if(!sim::campaign::armed(f))cue.task=Task::coast;
    else {
        const auto& h=f.hud;
        cue.task=Task::lineUp;
        cue.mark.y=phase==Phase::wide?d::wide_end.y:phase==Phase::tight?d::tight_gate.y:
                   phase==Phase::arrived?d::approach_alt_m:d::outer_height_m;
        if(h.target<0)return;
        const auto& vessel=f.vessels[std::size_t(h.target)];
        const bool away=std::ranges::any_of(f.shots,[](const sim::Projectile& shot){
            return shot.active&&!shot.enemy&&shot.kind==sim::Shot::orange;
        });
        if(away||vessel.hull.front().leak>0)cue.task=Task::fall;
        else if(f.stock.oranges<=0)cue.supply=true;
        else if(h.inBasket)cue.task=Task::drop;
        // Steer toward the deck at the expected arrival time, rather
        // than its wake. The drop itself uses the unmodified ballistic path.
        const float lead=h.impactSeconds+std::max(0.f,h.releaseIn);
        cue.centered=h.dropSolution&&std::abs(h.crossTrack)<d::approach_trim_m;
        cue.mark.x=vessel.position.x+vessel.velocity.x*lead;
        cue.mark.z=vessel.position.z+vessel.velocity.z*lead;
        if(cue.task==Task::fall)cue.mark.y=jet.position.y;
    }
}

inline bool flareWindow(const sim::State& jet,const sim::Encounter& f) {
    if(!f.hud.incoming||!f.stock.flares)return false;
    constexpr auto reach=flares_data::draw_radius_m+missile_data::incoming_speed_mps*flares_data::life_s;
    return std::ranges::any_of(f.shots,[&](const auto& shot){
        return shot.active&&shot.enemy&&shot.kind==sim::Shot::missile&&shot.decoy<0&&
               glm::distance(shot.position,jet.position)<=reach;
    });
}

inline void gulfGuide(RouteGuide& cue,const sim::State& jet,const sim::Encounter& f) {
    using namespace sim;
    using Task=RouteGuide::Task;
    const auto& h=f.hud;
    if(f.route.phase==outbound::Phase::echoFork)cue.task=Task::choose;
    else if(outbound::sonar(f))cue.task=Task::ping;
    else if(outbound::refill(f))cue.supply=true;
    else {
        cue.task=h.target<0&&!f.vessels.front().flat?Task::lock:Task::wait;
        cue.progress=f.stock.lock;
        cue.mark.y=f.route.high?peel_data::north_attack_m:peel_data::south_attack_m;
        const bool away=std::ranges::any_of(f.shots,[&](const auto& shot){
            return shot.active&&!shot.enemy&&shot.kind==Shot::missile&&shot.target==h.target;
        });
        if(h.target>=0&&!away&&f.vessels[std::size_t(h.target)].hull.front().leak<=0) {
            if(f.stock.missiles>0)cue.task=f.stock.lock>=1?Task::launch:Task::lock;
            else if(h.hasLead&&h.distance<swan_data::pilot_fire_m)cue.task=Task::gun;
            else cue.supply=true;
        }
        if(flareWindow(jet,f)) {
            cue.task=Task::flare;
            cue.supply=false;
        }
    }
}

inline RouteGuide outboundGuide(const sim::State& jet,const sim::Encounter& f) {
    using namespace sim;
    using Turn=RouteGuide::Turn;
    using Task=RouteGuide::Task;
    using Height=Guidance::Height;
    using Phase=outbound::Phase;
    namespace v=swan_data;
    constexpr float deg=180.f/std::numbers::pi_v<float>;
    const auto phase=f.route.phase;
    const auto& h=f.hud;
    RouteGuide cue;
    if(!outbound::guided(f))return cue;
    const bool shipping=f.mission==campaign::barges;
    const bool precision=f.mission==campaign::precision;
    const bool descending=phase==Phase::trim;
    cue.mark=h.waypoint;
    cue.progress=f.route.signal;
    if(f.mission==campaign::submarine)gulfGuide(cue,jet,f);
    else if(precision)cue.task=phase==Phase::display?Task::choose:descending?Task::trim:
                          coast::bankBonus(f)?Task::bank:Task::formation;
    else if(shipping)shippingGuide(cue,jet,f);
    else if(outbound::patrol(f)) {
        const bool inbound=std::ranges::any_of(f.shots,[&](const Projectile& shot){
            return shot.active&&!shot.enemy&&shot.kind==Shot::missile&&shot.target==h.target;
        });
        const bool close=h.hasLead&&h.distance<v::pilot_fire_m;
        // The missile disappears at impact. Its single-chamber target
        // can still be locked until it finishes deflating.
        const bool punctured=h.target>=0&&f.vessels[std::size_t(h.target)].hull.front().leak>0;
        if(inbound||punctured)cue.task=Task::wait;
        else if(f.stock.missiles>0)cue.task=f.stock.lock>=1?Task::launch:Task::lock;
        else if(close)cue.task=Task::gun;
        else cue.supply=true;
        cue.progress=f.stock.lock;
    } else if(outbound::pursuit(f)) {
        const float gap=glm::distance(jet.position,cue.mark);
        cue.task=gap>swan_data::trail_capture_m?Task::regain:
                 f.route.heard?Task::follow:Task::track;
        if(f.route.heard)cue.progress=1;
    } else if(phase==Phase::tank)cue.supply=true;
    else if(phase==Phase::fork)cue.task=Task::choose;
    else cue.task=f.route.tracking?Task::listen:Task::align;
    // The first inlet marker also serves as an optional rendezvous.
    if(cue.supply||(phase==Phase::inlet&&f.route.station==0))
        cue.mark=serviceLane(f.juiceBox,jet.heading);
    if(cue.supply) {
        cue.task=f.stock.rearm>0?Task::stay:Task::rearm;
        cue.progress=f.stock.rearm;
    }
    const auto d=cue.mark-jet.position;
    const auto approach=descending?coast::approach(jet,f):coast::Approach{};
    cue.bearing=(descending?approach.bearing:std::atan2(d.x,-d.z))*deg;
    cue.angle=std::remainder(cue.bearing-jet.heading*deg,360.f);
    cue.distance=glm::length(d);
    cue.altitude=descending?cue.mark.y:std::max(cue.mark.y,v::pilot_floor_m);
    cue.power=jet.mode==Mode::sim&&jet.speed<v::pilot_power_mps;
    cue.slow=cue.supply&&jet.speed>v::tank_approach_mps;
    if(phase==Phase::marsh||phase==Phase::lakes||phase==Phase::city||
       cue.task==Task::sweep||cue.task==Task::coast||cue.task==Task::ping||
       (precision&&cue.task!=Task::choose)) {
        cue.centered=(precision||cue.task==Task::ping)?f.route.tracking:!shipping&&outbound::centered(jet,f);
        cue.preview=cue.distance<v::route_preview_m;
        const auto next=outbound::nextLeg(f);
        cue.nextAngle=std::remainder(std::atan2(next.x,-next.z)*deg-cue.bearing,360.f);
    }
    const bool racing=outbound::boats(f)&&!cue.supply;
    const bool combat=(outbound::patrol(f)||racing)&&!cue.supply;
    const bool pass=shipping&&campaign::armed(f)&&!cue.supply;
    // After a miss, give the aircraft room for another real pass. A
    // tight turn directly at a deck below us can trap it inside the bank.
    if(pass&&cue.task==Task::lineUp&&cue.distance<tide_data::approach_reset_m&&
       (std::abs(cue.angle)>tide_data::approach_reset_deg||(h.dropSolution&&h.releaseIn<0)))
        cue.task=Task::extend;
    if(precision&&!descending&&cue.task!=Task::choose&&cue.distance<tide_data::approach_reset_m&&
       std::abs(cue.angle)>tide_data::approach_reset_deg)cue.task=Task::extend;
    if((cue.task==Task::ping||(racing&&cue.task==Task::lock))&&cue.distance<tide_data::approach_reset_m&&
       std::abs(cue.angle)>tide_data::approach_reset_deg)cue.task=Task::extend;
    // A normal refill finishes beyond the centre of the service area.
    // Hold the entry line as the blimp moves behind the aircraft.
    const bool straight=cue.task==Task::stay||cue.task==Task::extend||(pass&&cue.task!=Task::lineUp)||
                        (racing&&(cue.task==Task::wait||cue.task==Task::launch||cue.task==Task::flare));
    if(straight)cue.angle=0;
    if(descending&&f.route.station+1==outbound::stations(f)&&
       std::abs(approach.crossing)<needle_data::approach_center_m&&
       std::abs(cue.angle)<needle_data::approach_pitch_deg)cue.angle=0;
    const auto dead=descending?needle_data::approach_turn_deg:
        pass?tide_data::approach_turn_deg:combat?v::turn_fight_deg:v::turn_hold_deg;
    const auto bank=std::abs(jet.bank)*deg;
    const bool tilting=bank>v::turn_level_deg;
    const auto rate=air_data::gravity_mps2*std::abs(std::tan(jet.bank))*deg/std::max(jet.speed,easy::slow_mps);
    const auto sensitivity=descending?coast::sensitivity(jet,f):1.f;
    cue.fine=sensitivity<1;
    const bool pressing=std::abs(jet.body.stick.y)>guidance_data::pitch_deadband*sensitivity;
    // Give the aircraft room to roll level. The director's bearing uses
    // the current heading, not a destination edited by the controls.
    const auto ahead=descending?needle_data::approach_lead_s:
        pass?tide_data::approach_lead_s:v::turn_rate_lead_s;
    const auto lead=jet.bank*cue.angle>0?rate*ahead:0.f;
    // A switch between drop lines can reverse the requested bank in a
    // single tick. Keep calling the new direction through that reversal.
    const bool easing=!pressing&&jet.mode==Mode::easy&&
        (f.mission==campaign::swans||std::abs(cue.angle)<=v::turn_pitch_deg);
    if(tilting&&(easing||std::abs(cue.angle)<=dead+lead||
                 (jet.mode==Mode::sim&&jet.bank*cue.angle<0)))cue.turn=Turn::level;
    else if(jet.mode==Mode::sim&&bank>v::pilot_bank_deg)cue.turn=Turn::bank;
    else if(std::abs(cue.angle)>dead)cue.turn=cue.angle>0?Turn::right:Turn::left;
    const sim::campaign::Gate aim{cue.mark,0,descending?needle_data::approach_hold_m:v::route_height_m};
    cue.height=heightCue(jet,aim,cue.altitude);
    if(!descending&&std::abs(cue.altitude-jet.position.y)<v::pilot_level_m&&cue.height!=Height::release)
        cue.height=Height::hold;
    if((tilting||std::abs(cue.angle)>v::turn_pitch_deg)&&jet.position.y>v::pilot_floor_m)cue.height=Height::hold;
    if(descending&&!tilting&&std::abs(cue.angle)<needle_data::approach_pitch_deg&&
       cue.height!=Height::hold&&jet.mode==Mode::easy)cue.turn=Turn::hold;
    if(straight||(pass&&cue.distance<tide_data::approach_level_m)||
       (racing&&cue.distance<peel_data::steady_range_m))cue.height=Height::hold;
    // A folding contact or the bonus duck is never another delivery.
    if(h.target>=0&&(cue.task==Task::lock||cue.task==Task::lineUp))
        cue.canSwitch=std::ranges::count_if(f.vessels,[](const Vessel& v) {
            return v.active&&!v.flat&&!v.hidden&&v.hull.front().leak<=0;
        })>1;
    return cue;
}
} // namespace game
