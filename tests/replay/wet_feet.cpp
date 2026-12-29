#include "sim/combat.hpp"
#include "air_data.hpp"
#include "replay_data.hpp"
#include "training_script.hpp"
#include "wet_flight.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
using namespace sim;
constexpr float rad = std::numbers::pi_v<float> / 180;
constexpr int hz = static_cast<int>(easy::tick_hz);
constexpr int maxFlight = 4 * 60 * hz;

float ground(float x, float z) {
    // A level runway and open water. World tests exercise the island mesh.
    return std::abs(x) < runway::width_m && std::abs(z) < runway::length_m / 2 ? runway::center.y : 0;
}

struct Run {
    State jet;
    Encounter fight;
    glm::vec3 origin{};
    int checkpoints{}, shifts{};
    bool seenGulp{}, seenAssist{}, seenManual{}, bounced{};

    Run(Mode mode, Jet type) : jet(onRunway(mode, type)), fight(wetFeet(jet)) {}
    glm::vec3 position() const { return jet.position + origin; }
    void fly(const Input& input, const CombatInput& buttons = {}) {
        const auto at = position();
        const Environment world{.ground = ground(at.x, at.z), .runwayCenter = runway::center - origin};
        step(jet, input, world);
        combat(fight, jet, buttons, world, {.height = ground});
        for (int i = 0; i < fight.eventCount; ++i) {
            const auto cue = fight.events[static_cast<std::size_t>(i)].cue;
            if (cue == Cue::checkpoint) ++checkpoints;
            seenGulp |= cue == Cue::gulp;
        }
        seenAssist |= jet.landing;
        seenManual |= jet.mode == Mode::sim && input.gear;
        bounced |= jet.bounced;
        if (glm::length(jet.position) < replay_data::origin_threshold_m) return;
        const glm::vec3 delta{std::round(jet.position.x), 0, std::round(jet.position.z)};
        origin += delta;
        jet.position -= delta;
        shift(fight, delta);
        ++shifts;
    }
    bool won() const {
        std::printf("Jet %d mode %d: %.2f s, %d shifts, %d hits, %d pops, result %d\n",
                    static_cast<int>(jet.jet), static_cast<int>(jet.mode), static_cast<double>(fight.ticks) / hz,
                    shifts, fight.hits, fight.popped, static_cast<int>(fight.result));
        return fight.result == Result::won && fight.medals == 3 && fight.popped == 3 &&
               fight.hits >= 3 && jet.landed && jet.grounded && !jet.bailed && !bounced &&
               shifts > 0 && checkpoints == 3 && (jet.mode == Mode::easy ? seenAssist : seenManual && !seenAssist);
    }
};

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

float clip(float value, float bound = 1) {
    return std::clamp(value, -bound, bound);
}

// A recorded lesson for an analog stick. Use cues and instruments only,
// with no teleport, attitude edits, skipped combat or automatic Sim landing.
struct Lesson {
    int airborne{-1}, final{-1};
    enum class Leg { outbound, right, downwind, base, inbound } leg{Leg::outbound};

    Input controls(const Run& run, int frame) {
        const auto& s = run.jet;
        const auto at = run.position();
        if (s.liftedOff) airborne = frame;
        if (s.grounded) {
            if (s.landed) return {.throttle = -1, .brakes = true};
            return {.pitch = s.speed >= 80 ? 1.f : 0.f, .throttle = 1};
        }

        Input in;
        float bank = 0, height = 118, path = 0, speed = easy::cruise_mps;
        if (run.fight.beat == Beat::approach) {
            height = runway::approach.y;
            if (leg == Leg::outbound) leg = Leg::right;
            if (leg == Leg::right && std::abs(s.heading) > 167 * rad) leg = Leg::downwind;
            if (leg == Leg::downwind && at.z > 4000) leg = Leg::base;
            if (leg == Leg::base && std::abs(s.heading) < 8 * rad) {
                leg = Leg::inbound;
                final = frame;
            }
            if (leg == Leg::right || leg == Leg::base) bank = easy::bank_limit_deg * rad;
            if (leg == Leg::downwind) {
                const float heading = std::atan2(2 * wet_flight::turn_radius_m - at.x, -800.f);
                bank = clip(3 * std::remainder(heading - s.heading, 360 * rad), 65 * rad);
            }
            if (leg == Leg::inbound) {
                if (s.mode == Mode::easy) return {};
                speed = 90;
                const float wheels = runway::center.y + runway::wheel_height_m;
                const float slope = (runway::approach.y - wheels) / (runway::approach.z - 850);
                height = wheels + std::max(0.f, at.z - 850) * slope;
                path = -std::atan(slope);
                const float heading = clip(std::atan2(-at.x, 450.f), 30 * rad);
                bank = clip(7 * std::remainder(heading - s.heading, 360 * rad), 35 * rad);
                in.gear = frame == final;
                if (frame == final || frame == final + hz) in.flaps = 1;
                in.brakes = s.speed > 106;
            }
        }

        if (s.mode == Mode::easy) {
            in.roll = bank / (easy::bank_limit_deg * rad);
            in.pitch = clip((height - at.y) * .006f, .3f);
            return in;
        }
        if (airborne >= 0 && frame - airborne < 25) return {.pitch = 1, .throttle = 1};
        if (frame - airborne == 70) in.gear = true;
        if (frame - airborne == 100) in.flaps = -1;
        in.roll = clip((bank - s.bank) * 3 / static_cast<float>(aero::airframe(s.jet).rollRate));
        path += clip((height - at.y) * .006f, .24f);
        if (leg == Leg::inbound && at.y < 16) {
            const float above = at.y - runway::center.y - runway::wheel_height_m;
            path = std::max(path, -(.8f + .32f * above) / s.speed);
        }
        const float lift = std::cos(s.climb) + s.speed / air_data::gravity_mps2 * .8f * (path - s.climb);
        const float n = lift / std::max(std::cos(s.bank), .33f);
        in.pitch = clip(n >= 1 ? (n - 1) / 6 : (n - 1) / 3);
        float lever = leg == Leg::inbound ? .22f : .28f;
        lever += clip((speed - s.speed) * .04f, .9f) + std::sin(s.climb) * .9f + std::abs(s.bank) * .14f;
        in.throttle = clip(5 * (lever - s.throttle));
        return in;
    }
};

bool lesson(Mode mode, Jet jet) {
    Run run(mode, jet);
    Lesson pilot;
    const auto& f = run.fight;
    const int carried = f.stock.missiles;
    for (int i = 0; i < maxFlight && f.result == Result::flying; ++i) {
        const int fired = carried - f.stock.missiles;
        const bool twins = f.beat == Beat::parade;
        run.fly(pilot.controls(run, i), {
            .guns = f.beat == Beat::range && f.hud.distance > 1 && f.hud.distance < 1470,
            .missile = twins && f.stock.lock == 1 && fired < 2,
            .lock = twins && fired == 1 && f.hud.target == 1});
    }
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
