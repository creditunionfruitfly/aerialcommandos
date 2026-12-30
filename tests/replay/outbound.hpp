#pragma once
#include "act.hpp"
#include "lesson.hpp"
#include "game/outbound.hpp"
#include "rig_view.hpp"
#include "tanker_fit.hpp"
#include "../world/assets.hpp"
#include <deque>

namespace route_rehearsal {
using namespace act_rehearsal;
using namespace wet_rehearsal;
using Phase=outbound::Phase;
using Guide=game::RouteGuide;
using Task=Guide::Task;
using Height=game::Guidance::Height;
using Profile=game::Logbook;
constexpr int usual=play::ticks(guidance_data::target_time_s);

// Check the whole sightline and the largest banked jet against the GLB
// bounds verified by pnpm art --check. Mirror the surface chase offer in
// src/camera/rigs.hpp without bringing any engine code into the CPU test.
inline bool clearOfTanker(const Sortie& r) {
    if(!r.f.tanker)return true;
    namespace view=rig_view;
    const auto& jet=r.jet;
    const auto pos=jet.position-r.f.juiceBox;
    const auto speed=std::clamp(jet.speed/view::high_speed,0.f,1.f);
    const auto back=view::chase_back_m+speed*view::chase_extra_m;
    const auto up=view::chase_up_m+speed*view::chase_up_speed_m+view::surface_eye_m;
    const auto eye=pos-forward(jet.heading,jet.climb)*back+glm::vec3(0,up,0);
    const auto low=glm::min(pos-tanker_fit::jet_radius_m,eye);
    const auto high=glm::max(pos+tanker_fit::jet_radius_m,eye);
    if(glm::any(glm::greaterThan(low,tanker_fit::high_m))||glm::any(glm::lessThan(high,tanker_fit::low_m)))
        return true;
    std::fprintf(stderr,"M%02d tanker clearance at tick %d, jet %.1f %.1f %.1f, eye %.1f %.1f %.1f\n",
                 r.f.mission,int(r.f.ticks),pos.x,pos.y,pos.z,eye.x,eye.y,eye.z);
    return false;
}

// Fly the preceding short exercise to unlock this route. The rest of the
// campaign is already in the book. Replays cannot grant a first finish.
inline Profile promoted(int chapter,Mode mode,Jet type) {
    Profile p;
    p.start(mode,int(Difficulty::regular),type);
    for(int n=1;n<chapter-1;++n)p.medals[std::size_t(n-1)]=3;
    p.select(chapter-1);
    const auto previous=recorded(chapter-1,mode,type);
    p.award(previous.f,false,route::last);
    return p;
}

struct Hands {
    Input axis;
    CombatInput press;
};

struct Fix {
    int section,station,beat;
    explicit Fix(const Profile& p):section(p.section),station(p.station),beat(p.beat) {}
    explicit Fix(const Encounter& f):section(f.beat==Beat::departure?int(f.route.phase):0),
                                     station(f.route.station),beat(int(f.beat)) {}
    bool operator==(const Fix&) const=default;
};

// Use the instruments, not the flight model internals, to hold speed
// and balance the stick against bank in Sim.
inline Input analog(const State& jet,glm::vec3 mark,float cruise,bool steady=false) {
    const auto d=mark-jet.position;
    const auto yaw=std::remainder(std::atan2(d.x,-d.z)-jet.heading,360*rad);
    const auto bank=steady?0.f:clip(yaw*3.75f,66*rad);
    const auto path=steady?0.f:clip(d.y*.003f,.16f);
    const auto lift=std::cos(jet.climb)+jet.speed/air_data::gravity_mps2*.8f*(path-jet.climb);
    const auto load=lift/std::max(.33f,std::cos(jet.bank));
    return {.pitch=clip((load-1)/(load>=1?6.f:3.f)),
            .roll=clip((bank-jet.bank)*3/float(aero::airframe(jet.jet).rollRate)),
            .throttle=clip(((easy::cruise_mps-jet.speed)*.014f+cruise-jet.throttle)*3)};
}

// Normal flights and duck detours must start from the same controls. Easy
// reacts to the displayed commands after a fixed delay. Sim holds airspeed
// and load on the stick and waits the same interval on the buttons.
class RoutePilot {
    using Cue=game::Guidance::Cue;
    std::deque<Hands> queue;
    float cruise;
    bool alternate,skipDrop,switched{},dropping{},launching{},defending{};
    Cue previous=Cue::close;

    void attack(CombatInput& press,bool launch,bool flare) {
        press.missile=launch&&!launching;
        press.flares=flare&&!defending;
        launching=launch;
        defending=flare;
    }

    // On Easy use the branch selector. On Sim fly directly into the
    // alternate opening without touching the selector.
    void course(const Sortie& r,Hands& next,glm::vec3& mark,bool& steady) {
        using Turn=Guide::Turn;
        const auto& jet=r.jet;
        const auto& f=r.f;
        const auto cue=game::outboundGuide(jet,f);
        mark=cue.mark;
        if(cue.task==Task::choose&&alternate&&f.route.high) {
            if(jet.mode==Mode::sim)mark=f.route.alternate;
            else if(!switched) {next.press.lock=true; switched=true;}
        }
        next.axis.roll=float(cue.turn==Turn::right)-float(cue.turn==Turn::left);
        if(f.mission==route::swans||cue.turn==Turn::hold)
            next.axis.pitch=float(cue.height==Height::climb)-float(cue.height==Height::descend);
        if(f.mission==route::barges) {
            if(cue.task==Task::drop&&!dropping) {
                next.press.orange=!skipDrop;
                skipDrop=false;
            }
            dropping=cue.task==Task::drop;
            steady=dropping||cue.task==Task::extend||cue.task==Task::fall;
        } else if(f.mission==route::swans||f.mission==route::submarine) {
            next.press.guns=cue.task==Task::gun;
            attack(next.press,cue.task==Task::launch,cue.task==Task::flare);
            if(f.mission==route::swans)
                next.press.flares=f.hud.incoming&&f.stock.flares>0&&f.ticks%hz==0;
            else steady=launching||defending||cue.task==Task::wait||cue.task==Task::extend;
        }
        if(cue.task==Task::stay)steady=true;
    }

    void arrival(const Sortie& r,Hands& next,glm::vec3& mark,bool& steady) {
        const auto& f=r.f;
        const auto h=game::guidance(r.jet,f);
        mark=h.mark;
        mark.y=r.jet.position.y;
        if(f.mission==route::precision) {
            next.axis.pitch=float(h.height==Height::climb)-float(h.height==Height::descend);
        } else if(f.mission==route::swans) {
            if(h.cue!=previous) {
                next.press.missile=h.cue==Cue::launch;
                next.press.lock=h.cue==Cue::pair;
                previous=h.cue;
            }
            if(h.cue==Cue::turn)next.axis.roll=h.angle>0?1.f:-1.f;
        } else if(f.mission==route::submarine) {
            attack(next.press,h.cue==Cue::launch,game::flareWindow(r.jet,f));
            next.press.guns=h.cue==Cue::gun;
            steady=launching||h.cue==Cue::travel||h.cue==Cue::stay;
            if(h.cue==Cue::turn)next.axis.roll=h.angle>0?1.f:-1.f;
            next.axis.pitch=float(h.height==Height::climb)-float(h.height==Height::descend);
            if(next.axis.pitch!=0)mark.y=h.altitude;
        }
    }

  public:
    int drops{};
    RoutePilot(const Sortie& r,bool low,int delay,bool miss=false):
        queue(std::size_t(delay)),cruise(r.jet.throttle),alternate(low),skipDrop(miss) {}

    Hands inputs(const Sortie& r) {
        Hands next{};
        glm::vec3 mark{};
        bool steady=false;
        const bool courseActive=outbound::guided(r.f);
        if(courseActive)course(r,next,mark,steady);
        else arrival(r,next,mark,steady);
        queue.push_back(next);
        auto delayed=queue.front();
        queue.pop_front();
        if(r.jet.mode==Mode::sim)
            delayed.axis=r.f.mission==route::precision&&!courseActive?follow(r):analog(r.jet,mark,cruise,steady);
        drops+=int(delayed.press.orange);
        return delayed;
    }

    void fly(Sortie& r) {
        const auto hands=inputs(r);
        r.advance(hands.axis,hands.press);
    }
};
} // namespace route_rehearsal
