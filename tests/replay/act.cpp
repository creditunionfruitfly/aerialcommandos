#include "act.hpp"

namespace {
using namespace act_rehearsal;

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
bool followCues(int number, Mode mode) {
    using Cue = game::Guidance::Cue;
    Sortie run(number,mode,Jet::tangent);
    Cue previous = Cue::close;
    int delay = 0;
    for (int i=0;i<play::ticks(150)&&run.f.result==Result::flying;++i) {
        const auto guide=game::guidance(run.jet,run.f);
        const auto cue=guide.cue;
        if (cue!=previous) { previous=cue; delay=0; }
        const bool press=++delay==play::ticks(guidance_data::target_time_s);
        const auto in=number==route::precision?follow(run):Input{};
        run.advance(in,{.missile=press&&cue==Cue::launch,.orange=press&&cue==Cue::drop,
                        .lock=press&&cue==Cue::pair});
    }
    if(run.f.result==Result::won)return true;
    std::fprintf(stderr,"Guidance stalled at M%02d mode %d, beat %d, signal %d, %d hits\n",
                 number,int(mode),int(run.f.beat),int(previous),run.f.hits);
    return false;
}
} // namespace

int main() {
    bool ok = true;
    for (int number = route::swans; number <= route::last; ++number)
        for (const auto mode : {Mode::easy, Mode::sim}) {
            ok &= exercise(number, mode, Jet::tangent);
            if(number!=route::precision||mode==Mode::sim)ok &= followCues(number,mode);
        }
    return ok ? 0 : 1;
}
