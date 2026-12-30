#include "sim/aero.hpp"
#include "sim/frames.hpp"
#include "aero_data.hpp"
#include "air_data.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
bool ok = true;
void close(double value, double expected, double tolerance, const char* name) {
    if (!(std::abs(value - expected) <= tolerance)) {
        std::fprintf(stderr, "%s: got %.9f vs %.9f (+/- %.6f)\n", name, value, expected, tolerance);
        ok = false;
    }
}
} // namespace

int main() {
    using namespace sim;
    constexpr double degrees = 180 / std::numbers::pi;
    const auto sea = aero::air(0), boundary = aero::air(11000), above = aero::air(12000);
    close(sea.temperature, 288.15, 0.001, "sea temp");
    close(sea.density, 1.225, 0.0001, "sea density");
    close(boundary.temperature, 216.65, 0.001, "tropopause temp");
    close(boundary.pressure, 22632.1, 0.1, "tropopause pressure");
    close(above.temperature, boundary.temperature, 1e-7, "isothermal");
    ok &= above.pressure < boundary.pressure;
    for (const auto& sample : aero_data::level_flight) {
        for (const auto jet : {Jet::tangent, Jet::pulpWagon, Jet::zephyrPeel}) {
            const auto& model = aero::airframe(jet);
            const auto row = aero::trim(jet, sample.speed_mps, sample.height_m);
            const auto c = aero::fit(row.alpha, 0, glm::dvec3(0.), {row.elevator * model.controlScale});
            const double qS = .5 * sea.density * sample.speed_mps * sample.speed_mps * model.area;
            close(c.drag * qS / model.weight(), row.thrustRatio * std::cos(row.alpha), 1e-8, "axial");
            close(c.lift * qS / model.weight() + row.thrustRatio * std::sin(row.alpha), 1, 1e-8, "vertical");
            close(c.pitch, 0, 1e-10, "moment");
            ok &= row.thrustRatio * model.weight() <= aero::dryThrust(model, sea.density);
            if (jet != Jet::tangent) continue;
            std::printf("v %.0f m/s  alpha %.4f deg  elevator %.4f deg  T/W %.6f\n",
                        sample.speed_mps, row.alpha * degrees, row.elevator * degrees, row.thrustRatio);
            close(row.alpha * degrees, sample.alpha_deg, .01, "alpha");
            close(row.elevator * degrees, sample.elevator_deg, .01, "elevator");
            close(c.lift, sample.C_L, .001, "lift");
            close(c.drag, sample.C_D, .0001, "drag");
            close(row.thrustRatio, sample.thrust_over_weight, .001, "thrust");
        }
    }
    for (const auto& sample : aero_data::steady_turns) {
        const double rate = air_data::gravity_mps2 * std::sqrt(sample.load_factor * sample.load_factor - 1) /
                            sample.speed_mps;
        close(rate * degrees, sample.turn_deg_s, .1, "turn rate");
        close(sample.speed_mps / rate, sample.radius_m, 1, "radius");
    }

    const glm::dvec3 rates{.03, -.08, .04};
    const auto pos = aero::fit(.12, .22, rates, {.06, .03, -.1});
    const auto neg = aero::fit(.12, -.22, {-rates.x, rates.y, -rates.z}, {.06, -.03, .1});
    close(pos.side, -neg.side, 1e-12, "side symmetry");
    close(pos.roll, -neg.roll, 1e-12, "roll symmetry");
    close(pos.yaw, -neg.yaw, 1e-12, "yaw symmetry");
    const auto restored = aero::controlsFor(.12, .22, rates, {pos.roll, pos.pitch, pos.yaw}, 1);
    close(restored.elevator, .06, 1e-9, "pitch control");
    close(restored.aileron, .03, 1e-9, "roll control");
    close(restored.rudder, -.1, 1e-9, "yaw control");
    const auto& base = aero::airframe(Jet::tangent);
    close(glm::length(base.acceleration(base.momentum(rates)) - rates), 0, 1e-9, "coupled inertia");
    return ok ? 0 : 1;
}
