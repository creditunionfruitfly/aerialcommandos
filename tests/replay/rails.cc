// This harness links the native camera headers alongside the GLM-only
// archive. The CPU preset remains device and renderer independent.
#include <engine/render/camera-director.hpp>
#include "act.hpp"
#include "game/dolly.hpp"
#include "lesson.hpp"
#include <array>
#include <cstdio>
#include <limits>

namespace {
using namespace sim;
namespace cam = engine::camera;
namespace dolly = game::dolly;

bool inspect(const dolly::Recorder& tape, glm::vec3 origin) {
    dolly::Track track;
    if (!track.choose(tape,origin)) return false;
    const int mission = tape.samples().front().fight.mission;
    constexpr std::array rates{84.,51.,39.};
    int guesses = 0;
    float minimum = std::numeric_limits<float>::infinity(), maximum = 0;
    double time = 0, previous = 0;
    std::size_t frames = 0;
    cam::Director cameras;
    dolly::Frame scene;
    while (time < tape.duration()) {
        tape.pose(float(time),origin,scene);
        const auto shot = track.shot(scene.jet,false);
        const auto distance = glm::length(scene.jet.position-shot.eye);
        if (!std::isfinite(distance) || !(distance > 0) || scene.fight.eventCount) return false;
        minimum = std::min(minimum,distance);
        maximum = std::max(maximum,distance);
        cameras.offer(5, shot, {int(dolly::priority),dolly::blend_s,dolly::blend_s,"Dolly"});
        cameras.step(frames ? float(scene.time-previous) : 0.f);
        guesses += cameras.changed() == cam::Change::guess;
        previous = scene.time;
        time += 1. / rates[frames++ % rates.size()];
    }
    std::printf("M%02d %.*s %zu views, %d guessed cuts, range %.1f to %.1f m\n",
                mission, int(track.name().size()), track.name().data(), frames, guesses,
                double(minimum), double(maximum));
    return guesses == 0 && !track.name().starts_with("rail.wide.");
}

bool wetFeet(Mode mode) {
    using namespace wet_rehearsal;
    Run run(mode, Jet::tangent);
    Lesson pilot;
    const auto& f = run.fight;
    const int carried = f.stock.missiles;
    dolly::Recorder tape;
    tape.reset();
    for (int i = 0; i < maxFlight && f.result == Result::flying; ++i) {
        run.fly(pilot.controls(run,i), engage(f,carried));
        tape.record(run.jet,f,run.origin);
    }
    return f.result == Result::won && tape.highlight() == dolly::Moment::landing && inspect(tape,run.origin);
}
} // namespace

int main() {
    bool passed = true;
    for (const auto mode : {Mode::easy,Mode::sim}) {
        passed &= wetFeet(mode);
        for (int mission = campaign::swans; mission <= campaign::last; ++mission) {
            auto run = act_rehearsal::recorded(mission,mode,Jet::tangent);
            passed &= run.finish().result == Result::won && inspect(run.recording,run.origin);
        }
    }
    return passed ? 0 : 1;
}
