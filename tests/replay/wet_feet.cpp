#include "lesson.hpp"
#include "training_script.hpp"

namespace {
using namespace wet_rehearsal;
bool scripted() {
    // Play the exact keys exported to the GPU, after the quiet player's Enter shortcut.
    Run run(Mode::easy, Jet::tangent);
    for (const auto& part : training_script::script) {
        const bool start = part.key == training_script::launch;
        const Input in{.pitch = start ? 1.f : 0.f, .roll = part.key == training_script::turn ? 1.f : 0.f,
                       .throttle = start ? 1.f : 0.f};
        for (int i = 0; i < part.frames && run.fight.result == Result::flying; ++i)
            run.fly(in, {.guns = part.key == training_script::guns});
    }
    return run.won() && run.seenGulp;
}

bool lesson(Mode mode, Jet jet) {
    Run run(mode, jet);
    Lesson pilot;
    const auto& f = run.fight;
    const int carried = f.stock.missiles;
    for (int i = 0; i < maxFlight && f.result == Result::flying; ++i)
        run.fly(pilot.controls(run, i), engage(f, carried));
    return run.won() && f.stock.missiles == carried - 2;
}

bool missed(Mode mode) {
    Run run(mode, Jet::tangent);
    for (int i = 0; i < maxFlight && run.fight.result == Result::flying; ++i)
        run.fly({.throttle = 1});
    const auto cause = mode == Mode::easy ? Reason::leftCourse : Reason::splash;
    return run.fight.result == Result::lost && run.fight.reason == cause && run.fight.medals == 0;
}
} // namespace

int main() {
    bool ok = scripted();
    for (const auto mode : {Mode::easy, Mode::sim}) {
        for (const auto jet : {Jet::tangent, Jet::pulpWagon, Jet::zephyrPeel}) ok &= lesson(mode, jet);
        ok &= missed(mode);
    }
    if (!ok) std::fprintf(stderr, "Wet Feet did not produce the expected campaign results\n");
    return ok ? 0 : 1;
}
