#include "sim/flight.hpp"
#include "sim/frames.hpp"
#include "sim/physics.hpp"
#include "handling.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
using namespace sim;
constexpr double rad = std::numbers::pi / 180;
constexpr int hz = static_cast<int>(easy::tick_hz);
constexpr Environment field{.ground = runway::center.y};
bool ok = true;

void expect(bool test, const char* message) {
    if (!test) std::fprintf(stderr, "%s\n", message);
    ok &= test;
}

void launch(Mode mode, Jet jet) {
    auto s = onRunway(mode, jet);
    const auto start = s.position;
    step(s, {.brakes = true, .gear = true}, field);
    expect(s.position == start && s.gear == 1, "Ramp brake or weight-on-wheels gear lock");
    int liftoffs = 0, airborne = 0;
    for (int i = 0; i < 25 * hz; ++i) {
        const bool rotate = mode == Mode::easy || s.speed >= 80;
        step(s, {.pitch = rotate && airborne < hz / 2 ? 1.f : 0.f,
                 .throttle = i < 16 * hz ? 1.f : 0.f,
                 .gear = airborne == 2 * hz, .flaps = airborne == 3 * hz ? -1 : 0}, field);
        if (s.liftedOff) ++liftoffs;
        if (!s.grounded) ++airborne;
    }
    expect(liftoffs == 1 && !s.grounded && !s.bailed && s.position.y > 60, "Unclean launch");
    expect(s.gear == 0 && s.flaps == 0, "Gear or flaps not stowed");
    if (mode == Mode::sim) expect(s.throttle == 1, "Sim power did not stay set");
}

void arrival(State s, Environment env) {
    int touched = 0;
    bool bounced = false;
    for (int i = 0; i < 70 * hz; ++i) {
        const bool braking = s.grounded && s.mode == Mode::sim;
        const bool airborne = !s.grounded;
        step(s, {.throttle = braking ? -1.f : 0.f, .brakes = braking}, env);
        if (airborne && s.grounded) ++touched;
        bounced |= s.bounced;
    }
    const auto local = s.position - env.runwayCenter;
    expect(!bounced && !s.bailed && s.grounded && s.landed && touched == 1, "Failed landing");
    expect(std::abs(local.x) < runway::width_m / 2 && std::abs(local.z) < runway::length_m / 2 &&
           std::abs(local.y - runway::wheel_height_m) < .001f &&
           glm::length(s.velocity) < handling::stopped_mps, "Missed runway or unable to stop");
}

void envelope() {
    auto s = airStart(Mode::sim, {0, 320, 0});
    step(s, {.flaps = 1, .trim = 1});
    expect(s.trim > 0 && s.flaps > 0 && s.flaps < handling::flap_step, "Sim trim or flap travel");
    step(s, {.flaps = -1, .reset = true});
    step(s, {});
    expect(s.trim == 0 && s.flaps == 0, "Reset trim or retract flaps");
    for (int i = 0; i < hz; ++i) step(s, {.yaw = 1});
    expect(s.heading > 0 && s.beta < -4 * rad, "Positive yaw must point right with leftward slip");
    for (int i = 0; i < hz; ++i) step(s, {.roll = 1});
    expect(std::abs(s.body.rates.x - aero::airframe(s.jet).rollRate) < 1 * rad, "Full roll rate");

    s = airStart(Mode::sim, {500, 320, 0});
    for (int i = 0; i < 10 * hz; ++i) step(s, {.pitch = -1});
    expect(s.bailed && !s.bounced && s.speed == 0, "Sim must release the pool float");
    s = approach();
    step(s, {.pitch = 1});
    expect(!s.landing, "Pilot must be able to break off final");

    s = airStart(Mode::sim, {0, 320, 0}, 0, 260);
    bool narrowing = false;
    for (int i = 0; i < 7 * hz; ++i) {
        step(s, {.pitch = 1, .throttle = 1});
        narrowing |= s.highGSeconds >= handling::high_g_seconds;
    }
    expect(narrowing, "Sustained high g did not reach the view threshold");
    for (int i = 0; i < hz; ++i) step(s, {});
    expect(s.highGSeconds == 0, "High g time did not clear");

    // Reproduce the control coupling that used to reverse bank authority
    // in a slow turn. Keep pressure in reserve even at altitude.
    s = airStart(Mode::easy, {0, 8000, 0}, 0, 120, Jet::zephyrPeel);
    for (int i = 0; i < 45 * hz; ++i) {
        step(s, {.pitch = 1, .roll = 1});
        if (std::abs(s.bank) > (easy::bank_limit_deg + 1) * rad || s.stall ||
            std::abs(s.climb) > easy::climb_limit_deg * rad || !std::isfinite(s.speed)) {
            expect(false, "Easy entered a spiral at low dynamic pressure");
            break;
        }
    }
    expect(s.position.y > 8000, "Easy lost altitude under climb command");
}

double pull(int divisions) {
    auto s = airStart(Mode::sim, {0, 600, 0}, 0, 200);
    bool warned = false, pulled = false;
    for (int i = 0; i < hz * 4; ++i) {
        const auto before = s;
        physics::integrate(s, {.pitch = 1, .throttle = 1}, {}, divisions);
        const auto middle = interpolate(before, s, .5f);
        const auto nose = forward(middle.heading, middle.pitch);
        const auto expected = glm::vec3(frames::toWorld(middle.body.attitude, {1, 0, 0}));
        if (!(glm::length(nose - expected) < .0001f)) {
            expect(false, "Render interpolation jumped through vertical");
            break;
        }
        warned |= s.stall;
        pulled |= s.load > handling::high_g_threshold;
    }
    expect(warned && pulled && s.alpha <= (handling::limit_alpha_deg + .1) * rad,
           "Pull outside the expected envelope");
    return s.speed;
}
} // namespace

int main() {
    for (const auto jet : {Jet::tangent, Jet::pulpWagon, Jet::zephyrPeel}) {
        for (const auto mode : {Mode::easy, Mode::sim}) {
            launch(mode, jet);
            arrival(approach(mode, jet), field);
        }
        for (const float side : {-1.f, 1.f}) {
            const auto start = runway::approach + glm::vec3{side * 540, 155, 0};
            auto s = airStart(Mode::easy, start, side * static_cast<float>(34 * rad), easy::boost_mps, jet);
            const glm::vec3 shift{4096, 0, -4096};
            s.position -= shift;
            arrival(s, {.ground = 0, .wind = {side * 10, 0, 0}, .runwayCenter = runway::center - shift});
        }
    }
    envelope();
    const double coarse = pull(1), game = pull(2), fine = pull(8);
    std::printf("Pull speeds at 1, 2 and 8 subdivisions: %.3f, %.3f, %.3f m/s\n", coarse, game, fine);
    expect(std::isfinite(coarse) && std::abs(game / fine - 1) < .01, "Two-step solver outside 1% of eight");
    return ok ? 0 : 1;
}
