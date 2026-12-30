#pragma once
#include "act.hpp"
#include "lesson.hpp"
#include "game/outbound.hpp"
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
} // namespace route_rehearsal
