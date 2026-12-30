#pragma once
#include "game/guidance.hpp"
#include "sim/outbound.hpp"
#include "air_data.hpp"
#include "swan_data.hpp"
#include <numbers>

namespace game {
// Cockpit advice goes one way. Both a replay pilot and the HUD see the
// same compass, pursuit contact and release cues.
struct RouteGuide {
    enum class Turn { hold, left, right, level, bank };
    enum class Task { follow, regain, track, lock, launch, gun, wait, rearm, stay, choose, listen, align };
    Turn turn{};
    Task task{};
    Guidance::Height height{};
    glm::vec3 mark{};
    float bearing{},angle{},distance{},altitude{},progress{},nextAngle{};
    bool supply{},preview{},centered{},power{},slow{};
};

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
    if(!outbound::active(f))return cue;
    cue.mark=h.waypoint;
    cue.progress=f.route.signal;
    if(outbound::patrol(f)) {
        const bool inbound=std::ranges::any_of(f.shots,[&](const Projectile& shot){
            return shot.active&&!shot.enemy&&shot.kind==Shot::missile&&shot.target==h.target;
        });
        const bool close=h.hasLead&&h.distance<v::pilot_fire_m;
        if(inbound)cue.task=Task::wait;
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
    if(cue.supply) {
        cue.mark=f.juiceBox;
        cue.task=f.stock.rearm>0?Task::stay:Task::rearm;
        cue.progress=f.stock.rearm;
    }
    const auto d=cue.mark-jet.position;
    cue.bearing=std::atan2(d.x,-d.z)*deg;
    cue.angle=std::remainder(cue.bearing-jet.heading*deg,360.f);
    cue.distance=glm::length(d);
    cue.altitude=std::max(cue.mark.y,v::pilot_floor_m);
    cue.power=jet.mode==Mode::sim&&jet.speed<v::pilot_power_mps;
    cue.slow=cue.supply&&jet.speed>v::tank_approach_mps;
    if(phase==Phase::marsh||phase==Phase::lakes||phase==Phase::city) {
        cue.centered=outbound::centered(jet,f);
        cue.preview=cue.distance<v::route_preview_m;
        const auto next=outbound::nextLeg(f);
        cue.nextAngle=std::remainder(std::atan2(next.x,-next.z)*deg-cue.bearing,360.f);
    }
    const bool combat=outbound::patrol(f)&&!cue.supply;
    const auto dead= combat?v::turn_fight_deg:v::turn_hold_deg;
    const auto bank=std::abs(jet.bank)*deg;
    const bool tilting=bank>v::turn_level_deg;
    const auto rate=air_data::gravity_mps2*std::abs(std::tan(jet.bank))*deg/std::max(jet.speed,easy::slow_mps);
    const bool pressing=std::abs(jet.body.stick.y)>guidance_data::pitch_deadband;
    // Give the aircraft room to roll level. The director's bearing uses
    // the current heading, not a destination edited by the controls.
    const auto lead=jet.bank*cue.angle>0?rate*v::turn_rate_lead_s:0.f;
    if(tilting&&((!pressing&&jet.mode==Mode::easy)||std::abs(cue.angle)<=dead+lead||
                 (jet.mode==Mode::sim&&jet.bank*cue.angle<0)))cue.turn=Turn::level;
    else if(jet.mode==Mode::sim&&bank>v::pilot_bank_deg)cue.turn=Turn::bank;
    else if(std::abs(cue.angle)>dead)cue.turn=cue.angle>0?Turn::right:Turn::left;
    const sim::campaign::Gate aim{cue.mark,0,v::route_height_m};
    cue.height=heightCue(jet,aim,cue.altitude);
    if(std::abs(cue.altitude-jet.position.y)<v::pilot_level_m&&cue.height!=Height::release)
        cue.height=Height::hold;
    if((tilting||std::abs(cue.angle)>v::turn_pitch_deg)&&jet.position.y>v::pilot_floor_m)cue.height=Height::hold;
    return cue;
}
} // namespace game
