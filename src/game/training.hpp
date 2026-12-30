#pragma once
#include "sim/combat.hpp"
#include "air_data.hpp"
#include "duck_data.hpp"
#include "guidance_data.hpp"
#include "guns_data.hpp"
#include "handling.hpp"
#include "missile_data.hpp"
#include "replay_data.hpp"
#include "swan_data.hpp"
#include "wet_flight.hpp"
#include <algorithm>
#include <cmath>

namespace game {
// The pilot can reverse a lever on the tick before its animation moves.
// Both the command and the actual extension must agree for the landing cue.
enum class LandingCue { moving, gear, flaps, ready };
inline LandingCue landingCue(const sim::State& jet) {
    if(jet.gear!=float(jet.body.gearTarget)||jet.flaps!=float(jet.body.flapTarget))
        return LandingCue::moving;
    if(jet.gear<1)return LandingCue::gear;
    if(jet.flaps<1)return LandingCue::flaps;
    return LandingCue::ready;
}

// Wet Feet is the player's introduction to the instruments. The lesson
// reads only current flight data, never a clock or a recorded input.
enum class Lesson {
    power, rotate, level, holdFire, fire, missile, switchTarget, crossing, steam, climb, descend,
    right, left, south, release, final, brakes, rescue, circleRight, circleLeft, extend, goAround,
    aimRight, aimLeft
};

inline Lesson trainingRange(const sim::State& jet,const sim::Encounter& f) {
    using L=Lesson;
    const auto& h=f.hud;
    const bool pair=f.beat==sim::Beat::parade;
    const bool missiles=pair&&f.stock.missiles>0;
    const bool banked=std::abs(glm::degrees(jet.bank))>wet_flight::roll_out_deg;
    if(h.target<0)return missiles&&!banked?L::holdFire:L::level;
    // A missile can still be travelling when another lock is ready.
    // A punctured duck needs no more fruit, even if it hasn't folded yet.
    const auto covered=[&](int target) {
        const auto& toy=f.vessels[std::size_t(target)];
        if(!toy.active||toy.flat||toy.hull.front().leak>0)return true;
        return std::any_of(f.shots.begin(),f.shots.end(),[&](const auto& shot) {
            return shot.active&&!shot.enemy&&shot.kind==sim::Shot::missile&&shot.target==target;
        });
    };
    if(pair&&covered(h.target)) {
        for(int i:{1,2})if(i!=h.target&&!covered(i))return L::switchTarget;
        return L::crossing;
    }
    // Finish a burst normally. Once the leader is leaking, never ask
    // for another burst or a turn back through the collapsing duck.
    const bool firing=f.stock.gunWait>0&&!f.stock.overheated;
    if(!pair&&f.stock.missiles>0&&(!firing||h.distance<=duck_data::body_m)&&
       f.vessels[std::size_t(h.target)].hull.front().leak>0)return L::holdFire;
    if(missiles&&f.stock.lock>=1)return L::missile;
    if(!missiles&&f.stock.overheated)return L::steam;
    const auto bearing=[&](glm::vec3 d) {
        return std::remainder(glm::degrees(std::atan2(d.x,-d.z)-jet.heading),360.f);
    };
    const auto course=bearing(h.aim-jet.position);
    // Straight out past a missed target, then back in with room for a turn.
    // Keep banking through the reciprocal heading instead of switching sides.
    if(std::abs(course)>guidance_data::turn_cue_deg) {
        if(std::abs(course)>90&&h.distance<2*wet_flight::turn_radius_m&&
           std::abs(glm::degrees(jet.bank))<guidance_data::bank_level_deg)return L::extend;
        if(std::abs(course)>180-guidance_data::turn_cue_deg)
            return jet.bank<0?L::circleLeft:L::circleRight;
        return course<0?L::circleLeft:L::circleRight;
    }
    // The lead marker accounts for both velocities and the carrot's arc.
    // Once in range, teach the pilot to put that marker inside the duck's
    // angular width, leaving the assist available for height and drift.
    const bool sight=!pair&&h.hasLead;
    const auto mark=h.lead-jet.position;
    const auto error=sight?bearing(mark):course;
    const auto range=sight?std::hypot(mark.x,mark.z):h.distance;
    const bool steering=jet.body.stick.y*error>0;
    const float reserve=guns_data::assist_deg*.5f;
    const float margin=replay_data::gun_start_m*std::tan(glm::radians(reserve));
    const float radius=duck_data::body_m+(steering||sight?0.f:margin);
    const auto tolerance=missiles?missile_data::cone_deg*guidance_data::gate_tolerance:
        glm::degrees(std::atan2(radius,range));
    // Use Swan Song's turn lead. Let the wings settle before calling
    // the opposite direction or asking the player to fire.
    const float rate=air_data::gravity_mps2*std::abs(std::tan(jet.bank))/std::max(jet.speed,easy::slow_mps);
    const float lead=jet.bank*error>0?glm::degrees(rate)*swan_data::turn_rate_lead_s:0.f;
    // Avoid undoing the correction as soon as the stick starts moving.
    const bool starting=sight&&steering&&std::abs(glm::degrees(jet.bank))<wet_flight::wings_level_deg;
    if(std::abs(error)>tolerance+(starting?lead-reserve:lead)&&(!banked||steering)) {
        if(!pair&&covered(h.target))return L::level;
        return error>0?L::aimRight:L::aimLeft;
    }
    if(banked||std::abs(jet.body.stick.y)>guidance_data::pitch_deadband)return L::level;
    if(missiles)return L::holdFire;
    if(h.hasLead&&h.distance<replay_data::gun_start_m)return L::fire;
    return L::level;
}

inline Lesson lesson(const sim::State& jet,const sim::Encounter& f,glm::vec3 origin) {
    namespace t=wet_flight;
    using L=Lesson;
    if(jet.bailed)return L::rescue;
    if(jet.landed)return L::brakes;
    if(jet.landing)return L::final;
    if(jet.grounded)return jet.speed<t::pull_mps?L::power:L::rotate;
    const auto p=jet.position+origin;
    const float altitude=p.y+jet.velocity.y*t::lead_up_s;
    if(f.beat==sim::Beat::departure||jet.body.departing||
       (p.y<t::lower_m&&altitude<t::level_m&&jet.velocity.y>=0))return L::rotate;
    if(p.y<t::lower_m&&altitude<t::level_m)return L::climb;
    if(p.y>t::upper_m&&altitude>t::level_m)return L::descend;
    if(f.beat!=sim::Beat::approach)return trainingRange(jet,f);

    // Mirror the circuit if the pilot already broke left. Inside the
    // runway width, tiny yaw changes must not reverse the instruction.
    const float side=p.x<-runway::width_m?-1.f:1.f;
    const auto heading=glm::degrees(jet.heading);
    const auto bank=glm::degrees(jet.bank);
    const auto turn=[&](bool withCircuit){return withCircuit==(side>0)?L::right:L::left;};
    if(f.returning&&p.z>t::turn_start_m) {
        if(std::abs(heading)<t::final_deg)return L::release;
        if(std::abs(heading)<90)return heading<0?L::right:L::left;
        return turn(true);
    }
    if(f.returning&&std::abs(heading)<handling::approach_heading_deg) {
        if(p.z<runway::approach.z-handling::approach_depth_m)return L::goAround;
        return L::release;
    }
    // The downwind leg should leave two turn radii between us and the
    // runway. Adjust the bearing gradually, then give a single roll-out cue.
    const auto dir=heading*side;
    const auto angle=dir<-90?360+dir:dir;
    const auto remaining=t::turn_start_m-p.z;
    const auto offset=std::abs(p.x)-2*t::turn_radius_m;
    float bearing=180;
    if(std::abs(angle-180)<t::intercept_deg)
        bearing+=glm::degrees(std::atan2(offset,std::max(t::aim_m,remaining)));
    const float error=bearing-angle;
    const bool turning=jet.body.stick.y*side*error>0;
    // Before asking for a bank away from the circuit, project the
    // current southbound track to the turn. Keep the wings level if
    // that track already crosses inside the straight-ahead tolerance.
    if(!turning&&error<0&&std::abs(angle-180)<t::straight_deg) {
        const auto atTurn=offset-remaining*std::tan(glm::radians(angle-180));
        if(std::abs(atTurn)<t::aim_m*std::tan(glm::radians(t::straight_deg)))return L::south;
    }
    const bool settled=std::abs(bank)<t::wings_level_deg||bank*side*error>0;
    if((turning&&std::abs(error)>t::roll_out_deg)||(settled&&std::abs(error)>t::straight_deg))
        return turn(error>0);
    return L::south;
}
} // namespace game
