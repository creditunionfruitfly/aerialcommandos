// Export controller readings, never positions, targets or outcomes to apply.
#include "lesson.hpp"
#include <engine/input/shape.hpp>
#include <string_view>
#include <utility>

namespace {
using namespace wet_rehearsal;
constexpr auto samples = int(replay_data::pad_ticks);
static_assert(samples > 0 && samples <= hz / 10);

// Invert the default radial dead zone. Then let the renderer's own shaping
// function determine what the CPU pilot actually gets on the next tick.
constexpr engine::input::StickShape shape;
static_assert(shape.curve == 1 && !shape.invertX && !shape.invertY);
glm::vec2 stick(Input& next) {
    const float length = std::hypot(next.roll, next.pitch);
    if (!length) return {};
    const float scale = (shape.inner + (1 - shape.inner - shape.outer) * std::min(length, 1.f)) / length;
    const glm::vec2 raw{next.roll * scale, next.pitch * scale};
    auto shaped = engine::input::shapeStick({raw.x, -raw.y});
    const float size = std::hypot(shaped.x, shaped.y);
    if (size > 1) shaped /= size;
    next.roll = shaped.x;
    next.pitch = -shaped.y;
    return raw;
}

bool record(bool win) {
    Run run(Mode::sim, Jet::tangent);
    Lesson pilot;
    const auto& f = run.fight;
    const int carried = f.stock.missiles;
    Input held{};
    CombatInput trigger{};
    bool gear = false;
    int flaps = 0;
    std::printf("{\"ticksPerSample\":%d,\"hz\":%d,\"inputs\":[", samples, hz);
    for (int i = 0; i < maxFlight && f.result == Result::flying; ++i) {
        auto next = win ? pilot.controls(run, i) : Input{.throttle = 1};
        // Preserve momentary controls between browser samples.
        gear |= next.gear;
        if (next.flaps) flaps = next.flaps;
        if (i % samples) {
            run.fly(held, trigger);
            continue;
        }
        next.gear = std::exchange(gear, false);
        next.flaps = std::exchange(flaps, 0);
        const auto raw = stick(next);
        const auto fire = win ? engage(f, carried) : CombatInput{};
        std::printf("%s[%.9g,%.9g,%.9g,%d,%d,%d,%d,%d,%d]", i ? "," : "", raw.x, raw.y, next.throttle,
                    int(fire.guns), int(fire.missile), int(fire.lock), int(next.gear), int(next.brakes), next.flaps);
        held = next;
        held.gear = false;
        held.flaps = 0;
        trigger = {.guns = fire.guns};
        run.fly(next, fire);
    }
    std::puts("]}");
    return win ? f.result == Result::won && f.medals == 3 && f.popped == 3 && run.jet.landed
               : f.result == Result::lost && f.reason == Reason::splash && f.medals == 0;
}
} // namespace

int main(int argc, char** argv) {
    const std::string_view mode = argc == 2 ? argv[1] : "";
    if (mode != "win" && mode != "loss") return 2;
    return record(mode == "win") ? 0 : 1;
}
