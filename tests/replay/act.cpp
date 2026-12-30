#include "act.hpp"
#include <deque>

namespace {
using namespace act_rehearsal;

bool clueDirections() {
    using D=game::DuckHint;
    State pilot{};
    Encounter f{};
    auto& toy=f.vessels[std::size_t(sortie_data::duck_slot)];
    const auto hint=[&]{return game::duckHint(pilot,f);};
    const float offset=sortie_data::discovery_m*2;
    pilot.position={323,25,-76};
    pilot.heading=0;
    toy.position=pilot.position+glm::vec3(offset,0,-offset);
    toy.active=true;
    toy.hidden=true;
    if(hint()!=D::quiet)return false;
    f.campaign=true;
    if(hint()!=D::right)return false;
    pilot.heading=glm::radians(90.f);
    if(hint()!=D::left)return false;
    toy.position.z=pilot.position.z;
    if(hint()!=D::ahead)return false;
    toy.position.x=pilot.position.x-offset;
    if(hint()!=D::behind)return false;
    toy.hidden=false;
    if(hint()!=D::quiet)return false;
    toy.hidden=true;
    toy.position.x=pilot.position.x-sortie_data::duck_sight_m;
    if(hint()!=D::quiet)return false;
    f.secret=true;
    toy.active=false;
    return hint()==D::found;
}

bool exercise(int number, Mode mode, Jet type) {
    const auto run = recorded(number, mode, type).finish();
    const auto duplicate = recorded(number, mode, type).finish();
    const bool chase = number == route::precision;
    const bool boss = number == route::submarine;
    std::printf("M%02d mode %d aircraft %d, %.2f s, %d hits, %d pops, %d medals, %d shifts, result %d\n",
                number, int(mode), int(type), double(run.aircraft.ticks) / easy::tick_hz,
                run.hits, run.pops, run.medals, run.shifts, int(run.result));
    return run == duplicate && run.result == Result::won && run.medals == 3 &&
           run.hits == (chase ? 0 : boss ? 5 : 4) && run.pops == (chase ? 0 : boss ? 3 : 4) &&
           run.checkpoints == 2 && !run.aircraft.bailed && run.shifts > 1 &&
           run.reveals == int(boss) && run.rearmed == int(boss) && (run.salvos > 0) == boss;
}

// Follow just the HUD's advice with a small human reaction delay. A shot
// should never depend on knowing the exact frame in a recorded flight.
bool followCues(int number, Mode mode, int reactions=0) {
    using Height = game::Guidance::Height;
    std::deque<Height> delayed(std::size_t(reactions), Height::hold);
    using Cue = game::Guidance::Cue;
    Sortie run(number,mode,Jet::tangent);
    Cue previous = Cue::close;
    int delay = 0;
    for (int i=0;i<play::ticks(150)&&run.f.result==Result::flying;++i) {
        const auto guide=game::guidance(run.jet,run.f);
        const auto cue=guide.cue;
        if (cue!=previous) { previous=cue; delay=0; }
        const bool press=++delay==play::ticks(guidance_data::target_time_s);
        Input in{};
        if(number==route::precision) {
            if(mode==Mode::sim)in=follow(run);
            else {
                delayed.push_back(guide.height);
                const auto demand=delayed.front();
                delayed.pop_front();
                in.pitch=float(demand==Height::climb)-float(demand==Height::descend);
            }
        }
        run.advance(in,{.missile=press&&cue==Cue::launch,.orange=press&&cue==Cue::drop,
                        .lock=press&&cue==Cue::pair});
    }
    if(run.f.result==Result::won&&(number!=route::precision||run.f.medals==3))return true;
    std::fprintf(stderr,"Reaction delay %d ticks. ",reactions);
    std::fprintf(stderr,"Guidance stalled at M%02d mode %d, beat %d, signal %d, %d hits\n",
                 number,int(mode),int(run.f.beat),int(previous),run.f.hits);
    return false;
}
} // namespace

int main() {
    bool ok = clueDirections();
    if(!ok)std::fprintf(stderr,"Wrong hidden duck cue.\n");
    for (int number = route::swans; number <= route::last; ++number)
        for (const auto mode : {Mode::easy, Mode::sim}) {
            ok &= exercise(number, mode, Jet::tangent);
            if(number!=route::precision||mode==Mode::sim)ok &= followCues(number,mode);
        }
    // Read the same climb, release and hold prompts at the display rate
    // with reaction times from 0 to 600 ms. No recorded key times.
    for(int delay=0;delay<=play::ticks(.6f);++delay)
        ok &= followCues(route::precision,Mode::easy,delay);
    return ok ? 0 : 1;
}
