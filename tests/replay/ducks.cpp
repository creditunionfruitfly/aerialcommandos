#include "act.hpp"
#include "lesson.hpp"
#include "needle_data.hpp"

namespace {
using namespace act_rehearsal;
using wet_rehearsal::clip;
using wet_rehearsal::rad;
using Cue = game::Guidance::Cue;
using Height = game::Guidance::Height;

// Rehearse with normal stick and trigger inputs, on the same streamed
// terrain as the player. No placement at the collectible or scripted pop.
struct Pilot {
    wet_rehearsal::Lesson lesson;
    glm::vec3 start, right;
    int carried;
    int sighted = -1;
    float side{};
    Cue previous = Cue::close;
    int held{};

    explicit Pilot(const Sortie& run) :
        start(run.jet.position + run.origin),
        right(std::cos(run.jet.heading),0,std::sin(run.jet.heading)),
        carried(run.f.stock.missiles) {}

    void steer(const Sortie& run, Input& stick, int age) const {
        const auto& jet = run.jet;
        // A gentle S-turn. Move across by a little less on the bombing
        // run and beside Juice Box, then rejoin the original heading.
        const bool narrow = run.f.mission == route::barges || run.f.mission == route::submarine;
        const float aim = age >= 0 && age < play::ticks(15) ? side * (narrow ? 55.f : 90.f) : 0.f;
        const float cross = glm::dot(jet.position + run.origin - start, right);
        const float drift = glm::dot(jet.velocity,right);
        const float limit = run.f.mission == route::precision ? needle_data::bank_limit_deg-4 : 39;
        const float bank = clip(std::atan((.25f*(aim-cross)-.81f*drift)/air_data::gravity_mps2),limit*rad);
        if (jet.mode == Mode::easy) {
            stick.roll = bank / (easy::bank_limit_deg * rad);
            return;
        }
        stick.roll = clip(3*(bank-jet.bank)/float(aero::airframe(jet.jet).rollRate));
        const float lift = 1 + stick.pitch * (stick.pitch > 0 ? 6 : 3);
        const float load = lift / std::max(.7f,std::cos(jet.bank));
        stick.pitch = clip((load-1)/(load >= 1 ? 6.f : 3.f));
    }

    void fly(Sortie& run, int frame, int reaction) {
        const auto& jet = run.jet;
        const auto& f = run.f;
        const auto& toy = play::slot(f.vessels,int(sortie_data::duck_slot));
        const auto toDuck = toy.position - jet.position;
        if (sighted < 0 && toy.active && toy.hidden && glm::length(toDuck) < sortie_data::duck_sight_m) {
            sighted = frame;
            side = glm::dot(toDuck,right) > 0 ? 1.f : -1.f;
        }
        if (f.mission == 1) {
            const bool pass = sighted >= 0 && frame-sighted >= reaction && !f.secret &&
                              carried-f.stock.missiles >= 2;
            const auto stick = lesson.controls(jet,jet.position+run.origin,f.beat,frame,pass);
            run.advance(stick,wet_rehearsal::engage(f,carried));
            return;
        }
        const auto guide = game::guidance(jet,f);
        Input stick;
        if (f.mission == route::precision) {
            if (jet.mode == Mode::sim) stick = follow(run);
            else stick.pitch = float(guide.height==Height::climb)-float(guide.height==Height::descend);
        }
        if (sighted >= 0) steer(run,stick,frame-sighted-reaction);
        const auto cue = guide.cue;
        if (cue != previous) { previous=cue; held=0; }
        const bool press = ++held == play::ticks(guidance_data::target_time_s);
        run.advance(stick,{.missile=press&&cue==Cue::launch,.orange=press&&cue==Cue::drop,
                           .lock=press&&cue==Cue::pair});
    }
};

bool fly(int number, Mode mode, Jet jet, int reaction) {
    Sortie run(number,mode,jet);
    Pilot pilot(run);
    const auto& f = run.f;
    int found = -1;
    for (int frame=0; frame<wet_rehearsal::maxFlight && f.result == Result::flying; ++frame) {
        const auto& toy = play::slot(f.vessels,int(sortie_data::duck_slot));
        pilot.fly(run,frame,reaction);
        if (f.secret && found < 0) {
            found = frame;
            if (pilot.sighted < 0 || frame-pilot.sighted < reaction || toy.active || toy.flat ||
                glm::distance(toy.position,run.jet.position) >= sortie_data::discovery_m) return false;
        }
        if (f.mission == route::precision && (f.hits || f.popped || f.stock.rounds || run.jet.bailed)) return false;
    }
    std::printf("M%02d mode %d jet %d, reacted in %d ticks, found at %.2f s, end %.2f s, medal mask %d\n",
                number,int(mode),int(jet),reaction,double(found)/easy::tick_hz,double(f.ticks)/easy::tick_hz,
                f.medals);
    return f.result == Result::won && f.medals == 7 && found >= 0 && f.secret &&
           run.log.discoveries == 1 && run.recording.ready() && (number != 1 || run.jet.landed) &&
           (number != route::submarine || run.log.rearmed == 1);
}
} // namespace

int main() {
    bool passed = true;
    for (int n=1; n<=route::last; ++n)
        for (const auto mode : {Mode::easy, Mode::sim})
            for (const auto type : {Jet::tangent, Jet::pulpWagon, Jet::zephyrPeel})
                passed &= fly(n,mode,type,play::ticks(.6f));
    return passed ? 0 : 1;
}
