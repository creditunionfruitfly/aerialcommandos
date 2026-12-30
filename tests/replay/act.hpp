#pragma once
#include "act_scripts.hpp"
#include "air_data.hpp"
#include "gag_data.hpp"
#include "game/bookmark.hpp"
#include "game/guidance.hpp"
#include "game/recorder.hpp"
#include "peel_data.hpp"
#include "play_data.hpp"
#include "sim/campaign.hpp"
#include "sim/coast.hpp"
#include "sim/encounter.hpp"
#include "world/geo.hpp"
#include "world/sea.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace act_rehearsal {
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
    game::dolly::Recorder recording;
    glm::vec3 origin{0.f};
    Report log{};
    int cinematic{};
    explicit Sortie(int number, Mode mode, Jet type, Beat from = Beat::departure) :
        jet(onRunway(mode,type)), f(route::launch(jet, number, from)) { recording.reset();shiftIfNeeded(); }
    explicit Sortie(const game::Logbook& save,bool extended=false) :
        jet(onRunway(Mode(save.mode),save.campaignJet)),
        f(save.launch(jet,save.mission,Difficulty(save.difficulty),extended)) { recording.reset();shiftIfNeeded(); }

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
                              .noBail = f.mission == route::precision || outbound::coastal(f) ||
                                        world::protectedFlight(at.x,at.z)};
        step(jet, coast::controls(jet,f,axes), env);
        combat(f, jet, buttons, env, {world::height, world::blocked, world::sea::height});
        recording.record(jet,f,origin);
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
        using game::dolly::Moment;
        const auto expect=f.mission==route::precision?Moment::span:
                          f.mission==route::submarine?Moment::surface:Moment::launch;
        const bool replay=recording.ready()&&recording.highlight()==expect;
        log.aircraft = jet;
        log.result = replay?f.result:Result::lost;
        log.score = f.score;
        log.hits = f.hits;
        log.pops = f.popped;
        log.medals = f.medals;
        return log;
    }
};

// Sim's pitch axis commands load rather than climb angle. The test pilot
// reads the altimeter and climb rate, following the same visible lead jet.
inline Input follow(const Sortie& run) {
    const auto& s = run.jet;
    const float height = run.f.vessels[0].position.y;
    const float angle = std::clamp((height - s.position.y) * .002f,-.07f,.07f);
    const float load = std::cos(s.climb) + s.speed / air_data::gravity_mps2 * .8f * (angle - s.climb);
    return {.pitch = std::clamp((load - 1) / (load > 1 ? 6.f : 3.f), -1.f, 1.f)};
}

inline Sortie recorded(int number, Mode mode, Jet type) {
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
    return run;
}

} // namespace act_rehearsal
