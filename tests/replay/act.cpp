#include "act_scripts.hpp"
#include "air_data.hpp"
#include "gag_data.hpp"
#include "game/guidance.hpp"
#include "peel_data.hpp"
#include "play_data.hpp"
#include "sim/campaign.hpp"
#include "sim/encounter.hpp"
#include "world/geo.hpp"
#include "world/sea.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace {
using namespace sim;
namespace route = sim::campaign;

struct Report {
    State aircraft;
    Result result{};
    int score{}, hits{}, pops{}, checkpoints{}, medals{}, salvos{}, rearmed{}, shifts{};
    int reveals{}, discoveries{};
    bool operator==(const Report&) const = default;
};

struct Sortie {
    State jet;
    Encounter f;
    glm::vec3 origin{0.f};
    Report log{};
    int cinematic{};
    explicit Sortie(int number, Mode mode, Jet type, Beat from = Beat::departure) :
        jet(onRunway(mode,type)), f(route::launch(jet, number, from)) { shiftIfNeeded(); }

    void shiftIfNeeded() {
        auto delta = glm::vec3(jet.position.x,0,jet.position.z);
        if (glm::length(delta) < play_data::step_m) return;
        delta = glm::round(delta);
        origin += delta;
        jet.position -= delta;
        shift(f, delta);
        ++log.shifts;
    }
    void advance(const Input& axes, const CombatInput& buttons) {
        if (f.result != Result::flying) return;
        if (cinematic > 0) { --cinematic; return; }
        const auto before = f.beat;
        const auto at = jet.position + origin;
        const Environment env{.ground = world::height(at.x,at.z), .runwayCenter = runway::center - origin,
                              .obstacle = world::obstacle,
                              .noBail = f.mission == route::precision || world::protectedFlight(at.x,at.z)};
        step(jet, axes, env);
        combat(f, jet, buttons, env, {world::height, world::blocked, world::sea::height});
        if (f.beat != before) {
            ++log.checkpoints;
            if (route::boss(f)) {
                ++log.reveals;
                cinematic = play::ticks(peel_data::reveal_s + gag_data::boss_seconds);
            }
        }
        for (int i = 0; i < f.eventCount; ++i) {
            const auto& e = play::slot(f.events,i);
            log.salvos += e.cue == Cue::incoming;
            log.rearmed += e.cue == Cue::rearmed;
            log.discoveries += e.cue == Cue::medal && e.subject == 4;
        }
        shiftIfNeeded();
    }
    Report finish() {
        log.aircraft = jet;
        log.result = f.result;
        log.score = f.score;
        log.hits = f.hits;
        log.pops = f.popped;
        log.medals = f.medals;
        return log;
    }
};

// Sim's pitch axis commands load rather than climb angle. The test pilot
// reads the altimeter and climb rate, following the same visible lead jet.
Input follow(const Sortie& run) {
    const auto& s = run.jet;
    const float height = run.f.vessels[0].position.y;
    const float angle = std::clamp((height - s.position.y) * .002f,-.07f,.07f);
    const float load = std::cos(s.climb) + s.speed / air_data::gravity_mps2 * .8f * (angle - s.climb);
    return {.pitch = std::clamp((load - 1) / (load > 1 ? 6.f : 3.f), -1.f, 1.f)};
}

Report fly(int number, Mode mode, Jet type) {
    using namespace act_scripts;
    Sortie run(number,mode,type);
    constexpr std::span<const Segment> scripts[]{m2,m3,m4,m5};
    for (auto [key,frames] : scripts[number - 2]) {
        const CombatInput trigger{.missile = key == up, .orange = key == down,
                                  .flares = key == left, .lock = key == right};
        for (int i = 0; i < frames; ++i) {
            const Input axes = number == route::precision && mode == Mode::sim
                             ? follow(run) : Input{.pitch = float(key == s) - float(key == w)};
            run.advance(axes, trigger);
        }
    }
    return run.finish();
}

bool exercise(int number, Mode mode, Jet type) {
    const auto run = fly(number, mode, type);
    const auto duplicate = fly(number, mode, type);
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
