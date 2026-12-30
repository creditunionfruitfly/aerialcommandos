#pragma once
#include "guidance_data.hpp"
#include "juice_data.hpp"
#include "missile_data.hpp"
#include "sim/campaign.hpp"
#include "sortie_data.hpp"
#include "swan_data.hpp"
#include "tide_data.hpp"
#include <algorithm>
#include <cmath>

namespace game {
// A read-only picture of what the pilot can see. Never feeds steering,
// selection, ammunition or camera data back into the simulation.
struct Guidance {
    enum class Cue { close,turn,blocked,align,launch,pair,travel,wait,drop,correct,gate,level,service,stay,escort,gun };
    enum class Height { hold, release, climb, descend };
    Cue cue=Cue::close;
    Height height=Height::hold;
    glm::vec3 mark{};
    float angle{},range{},altitude{};
    int current{},total{};
    bool supply{},offCourse{};
};

// An optional direction clue above the scope. Keep the main panel
// clear for navigation, weapons, threat calls and protected approaches.
enum class DuckHint { quiet, left, right, ahead, behind, found };
inline DuckHint duckHint(const sim::State& jet,const sim::Encounter& f) {
    using D=DuckHint;
    // High Tide keeps its drop panel after the approach. Once in the
    // channel the optional duck and its recovery badge are available.
    if(!f.campaign||sim::outbound::active(f))return D::quiet;
    if(f.secret)return D::found;
    const auto& toy=f.vessels[std::size_t(sortie_data::duck_slot)];
    if(!toy.active||!toy.hidden||toy.flat)return D::quiet;
    const auto delta=toy.position-jet.position;
    if(glm::length(delta)>=sortie_data::duck_sight_m)return D::quiet;
    const float cs=std::cos(jet.heading),sn=std::sin(jet.heading);
    const float across=delta.x*cs+delta.z*sn;
    if(std::abs(across)>=sortie_data::discovery_m)return across>0?D::right:D::left;
    return delta.x*sn-delta.z*cs>=0?D::ahead:D::behind;
}

// Anticipate the distance the Easy assist will travel when the pilot
// releases pitch. Sim holds load instead, so it needs an explicit level-off.
inline Guidance::Height heightCue(const sim::State& jet,const sim::campaign::Gate& gate,float altitude) {
    namespace d=guidance_data;
    using H=Guidance::Height;
    const float error=altitude-jet.position.y;
    const float tolerance=std::min(d::level_tolerance_m,gate.halfHeight*d::gate_tolerance);
    const float rate=jet.velocity.y;
    const bool moving=std::abs(rate)>d::settled_mps;
    if(jet.mode==sim::Mode::easy) {
        const bool pressing=std::abs(jet.body.stick.x)>d::pitch_deadband;
        const auto coast=std::abs(rate)*(error>0?d::climb_out_s:d::descent_out_s)+d::lead_m;
        if((moving&&!pressing)||((pressing||moving)&&error*rate>0&&std::abs(error)<coast))return H::release;
    }
    if(std::abs(error)<=tolerance)return moving?H::release:H::hold;
    return error>0?H::climb:H::descend;
}

inline Guidance guidance(const sim::State& jet,const sim::Encounter& f) {
    namespace route=sim::campaign;
    using C=Guidance::Cue;
    const auto& h=f.hud;
    const auto& sheet=route::plan(f.mission);
    Guidance guide;
    guide.mark=h.waypoint;
    const bool delivery=f.mission==route::barges;
    const bool transit=route::survey(f);
    int incoming=0,needed=1;
    if(!transit&&h.target>=0) {
        const auto& v=f.vessels[std::size_t(h.target)];
        needed=0;
        for(int i=0;i<v.chambers;++i) {
            const auto& ch=v.hull[std::size_t(i)];
            if(ch.marked && ch.pressure>0 && !ch.leak)++needed;
        }
        if(delivery&&needed)needed=1;
        for(const auto& shot:f.shots)if(shot.active&&!shot.enemy&&
            ((shot.kind==sim::Shot::missile&&shot.target==h.target)||
             (delivery&&shot.kind==sim::Shot::orange)))++incoming;
    }
    const bool inFlight=incoming>=needed&&h.target>=0;
    const bool sub=f.mission==route::submarine;
    const auto bearing=[&](glm::vec3 mark) {
        const auto d=mark-jet.position;
        return std::remainder(glm::degrees(std::atan2(d.x,-d.z)-jet.heading),360.f);
    };
    const auto tanker=f.juiceBox-jet.position;
    const bool closeEnough=glm::length(tanker)<sortie_data::tank_hint_m;
    const bool onWay=glm::dot(tanker,jet.velocity)>0;
    const bool toRing=transit&&sub&&f.stock.missiles<int(missile_data::carried)&&
                      (onWay||(f.stock.rearm>0&&f.stock.rearm<1));
    // A lead point can stay in gun range long after it has gone behind
    // the wing. At that point the useful course is back to Juice Box.
    const bool guns=sub&&h.hasLead&&f.stock.missiles==0&&
                    std::abs(bearing(h.lead))<=guidance_data::turn_cue_deg;
    guide.supply=f.tanker&&!inFlight&&
        (toRing||(!transit&&!guns&&(delivery?f.stock.oranges==0:f.stock.missiles==0))||
         (closeEnough&&jet.juice>0&&onWay));
    if(guide.supply)guide.mark=sim::serviceLane(f.juiceBox,jet.heading);
    const auto d=guide.mark-jet.position;
    guide.angle=bearing(guide.mark);
    guide.range=glm::length(d);
    guide.altitude=guide.mark.y;
    guide.offCourse=std::abs(guide.angle)>guidance_data::turn_cue_deg;
    if(transit) {
        guide.current=h.gate+1;
        for(std::size_t i=0;i<sheet.beats.size();++i) {
            const int gates=int(sheet.beats[i].gates.size());
            if(i<std::size_t(f.beat))guide.current+=gates;
            guide.total+=gates;
        }
    } else if(route::boss(f)) {
        guide.total=f.vessels[2].chambers;
        guide.current=std::min(guide.total,guide.total-needed+1);
    } else {
        for(const auto& beat:sheet.beats)for(const auto& hull:beat.wave)
            if(hull.kind!=sim::Kind::bigPeel)++guide.total;
        guide.current=std::min(guide.total,f.popped+1);
    }

    // The general arrow threshold is wider than the lock cone. Give
    // missile and refill approaches the outer course's finer turn cue.
    const bool correction=(guide.supply||sub||f.mission==route::swans)&&std::abs(guide.angle)>swan_data::turn_hold_deg;
    if(guide.supply) {
        if(f.stock.rearm>0) {
            guide.cue=C::stay;
            guide.offCourse=false;
        } else if(guide.offCourse||correction)guide.cue=C::turn;
        else {
            guide.cue=C::service;
            if(std::abs(d.y)>juice_data::rearm_height_m*guidance_data::gate_tolerance)
                guide.height=heightCue(jet,{guide.mark,0,juice_data::rearm_height_m},guide.altitude);
        }
    }
    else if(inFlight) {
        guide.cue=C::travel;
        if(f.mission==route::swans&&f.beat==sim::Beat::range) {
            const int other=h.target==1?2:1;
            const auto& swan=f.vessels[std::size_t(other)];
            if(swan.active&&!swan.flat&&!swan.hull[0].leak&&std::ranges::none_of(f.shots,[&](const auto& shot) {
                return shot.active&&!shot.enemy&&shot.kind==sim::Shot::missile&&shot.target==other;
            }))guide.cue=C::pair;
        }
    }
    else if(guide.offCourse||(correction&&!h.obstructed&&!guns&&f.stock.lock<1))guide.cue=C::turn;
    else if(transit)guide.cue=!sub&&std::abs(glm::degrees(jet.bank))>guidance_data::bank_level_deg?
                                      C::level:sub?C::escort:C::gate;
    else if(delivery) {
        if(h.inBasket)guide.cue=C::drop;
        else if(h.dropSolution&&h.releaseIn<0)guide.cue=C::turn;
        else if(h.dropSolution&&std::abs(h.crossTrack)>tide_data::burst_m)guide.cue=C::correct;
        else guide.cue=C::wait;
    } else if(h.obstructed)guide.cue=C::blocked;
    else if(guns)guide.cue=C::gun;
    else if(f.stock.lock>=1)guide.cue=C::launch;
    else if(guide.range<=missile_data::range_m)guide.cue=C::align;
    if(guide.cue==C::gate||(guide.cue==C::escort&&
       std::abs(d.y)>route::gate(f).halfHeight*guidance_data::gate_tolerance))
        guide.height=heightCue(jet,route::gate(f),guide.altitude);
    return guide;
}
} // namespace game
