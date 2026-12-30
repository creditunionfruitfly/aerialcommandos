#include "aero.hpp"
#include "aero_data.hpp"
#include "air_data.hpp"
#include "handling.hpp"
#include "pulp_data.hpp"
#include "reference_geometry.hpp"
#include "tangent_data.hpp"
#include "zephyr_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::aero {
namespace {
constexpr auto& t = aero_data::theta; // Table indices are one-based.
constexpr double rad = std::numbers::pi / 180;
constexpr double g = air_data::gravity_mps2;
constexpr double rho0 = double(air_data::pressure_Pa) /
                        (double(air_data::gas_constant_J_per_kgK) * air_data::temperature_K);

constexpr Airframe scaled(double mass, double inertia, double area, double thrust,
                          double control, double rate) {
    namespace base = reference_geometry;
    return {mass * base::mass_kg, area * base::S_m2, base::span_m, base::chord_m,
            inertia * base::Ixx_kgm2, inertia * base::Iyy_kgm2, inertia * base::Izz_kgm2,
            inertia * base::Ixz_kgm2, thrust, control, rate * rad};
}

double pitchBase(double a, double q) {
    return t[29] + a * (t[30] + t[38] * a * a * a) +
           q * (t[31] + a * (t[33] + a * (t[34] + a * t[36])));
}

double pitchAuthority(double a) {
    return t[32] + a * a * (t[35] + a * t[37]);
}
} // namespace

Air air(double height) {
    using namespace air_data;
    constexpr double gas = gas_constant_J_per_kgK;
    constexpr double lapse = lapse_K_per_m;
    const double below = std::clamp(height, 0.0, double(ceiling_m));
    const double temperature = temperature_K - below * lapse;
    double pressure = pressure_Pa * std::pow(temperature / temperature_K, g / (gas * lapse));
    if (height > ceiling_m) pressure *= std::exp(-g * (height - ceiling_m) / (gas * temperature));
    return {temperature, pressure, pressure / (gas * temperature),
            std::sqrt(ratio_specific_heats * gas * temperature)};
}

const Airframe& airframe(Jet jet) {
    namespace t1 = tangent_data;
    namespace p = pulp_data;
    namespace z = zephyr_data;
    static constexpr auto tangent = scaled(t1::mass, t1::inertia, t1::area, t1::thrust, t1::control, t1::roll_dps);
    static constexpr auto pulp = scaled(p::mass, p::inertia, p::area, p::thrust, p::control, p::roll_dps);
    static constexpr auto zephyr = scaled(z::mass, z::inertia, z::area, z::thrust, z::control, z::roll_dps);
    if (jet == Jet::pulpWagon) return pulp;
    if (jet == Jet::zephyrPeel) return zephyr;
    return tangent;
}

double Airframe::weight() const {
    return mass * g;
}

glm::dvec3 Airframe::momentum(glm::dvec3 rates) const {
    return {xx * rates.x - xz * rates.z, yy * rates.y, zz * rates.z - xz * rates.x};
}

glm::dvec3 Airframe::acceleration(glm::dvec3 torque) const {
    const double det = xx * zz - xz * xz;
    return {(zz * torque.x + xz * torque.z) / det, torque.y / yy,
            (xx * torque.z + xz * torque.x) / det};
}

double dryThrust(const Airframe& jet, double density) {
    return handling::dry_weight_ratio * reference_geometry::mass_kg * g * jet.thrustScale *
           std::pow(density / rho0, handling::density_exponent);
}

double thrustRatio(double lever) {
    using namespace handling;
    if (lever <= dry_lever) return lever / dry_lever;
    const double fraction = (lever - dry_lever) / (1.0 - dry_lever);
    return std::lerp(1.0, double(boost_weight_ratio) / dry_weight_ratio, fraction);
}

double leverForRatio(double ratio) {
    using namespace handling;
    if (ratio <= 1) return std::max(0.0, ratio * dry_lever);
    const double extra = (ratio - 1) / (double(boost_weight_ratio) / dry_weight_ratio - 1);
    return std::lerp(double(dry_lever), 1.0, std::min(1.0, extra));
}

double dragRise(double mach) {
    using namespace handling;
    const double ramp = std::clamp((mach - drag_rise_mach) / (max_mach - drag_rise_mach), 0.0, 1.0);
    return transonic_drag * ramp * ramp;
}

Coefficients fit(double a, double b, glm::dvec3 normalized, Surfaces d) {
    const double p = normalized.x, q = normalized.y, r = normalized.z;
    const double e = d.elevator, u = d.aileron, v = d.rudder;
    // Grauer and Morelli, equation 17. The source fitted positive sideslip.
    // Reflect its quadratic yaw term to preserve odd symmetry to port.
    return {
        t[1] + a * (t[2] + q * t[3] + e * t[4] +
                    a * (t[5] + q * t[6] + e * t[7] + a * (t[8] + q * t[9] + a * t[10]))),
        t[11] * b + t[12] * p + t[13] * r + t[14] * u + t[15] * v,
        t[16] + t[18] * q + t[19] * e +
            a * (t[17] + t[20] * q + a * (t[21] + a * (t[22] + a * t[23]))),
        t[24] * b + t[25] * p + t[26] * r + t[27] * u + t[28] * v,
        pitchBase(a, q) + e * pitchAuthority(a),
        b * (t[39] + t[44] * std::abs(b) + t[45] * b * b) +
            t[40] * p + t[41] * r + t[42] * u + t[43] * v
    };
}

double elevatorFor(double alpha, double normalizedPitchRate, double moment) {
    return (moment - pitchBase(alpha, normalizedPitchRate)) / pitchAuthority(alpha);
}

Surfaces controlsFor(double alpha, double beta, glm::dvec3 normalized, glm::dvec3 moments, double scale) {
    const auto free = fit(alpha, beta, normalized, {});
    const double roll = moments.x - free.roll, yaw = moments.z - free.yaw;
    constexpr double determinant = t[27] * t[43] - t[28] * t[42];
    static_assert(determinant != 0);
    const auto surface = [scale](double value, double limit) {
        return std::clamp(value / scale, -limit * rad, limit * rad);
    };
    // A saturated rudder cannot contribute the moment the inverse assumed.
    // Reallocate its remaining roll request to preserve bank authority.
    const double rudder = surface((t[27] * yaw - t[42] * roll) / determinant, handling::rudder_deg);
    return {surface(elevatorFor(alpha, normalized.y, moments.y), handling::elevator_deg),
            surface((roll - t[28] * rudder * scale) / t[27], handling::aileron_deg), rudder};
}

Trim trim(Jet jet, double speed, double height) {
    const Airframe& model = airframe(jet);
    const Air outside = air(height);
    const double qS = .5 * outside.density * speed * speed * model.area;
    double low = aero_data::alpha_deg_0 * rad, high = aero_data::alpha_deg_1 * rad;
    Trim result{};
    // Set pitch moment and along-track acceleration to zero. The remaining
    // vertical force changes sign at the equilibrium angle of attack.
    for (int i = 0; i < 48; ++i) {
        const double a = (low + high) * .5;
        const double e = elevatorFor(a, 0, 0);
        auto c = fit(a, 0, glm::dvec3(0.), {e});
        c.drag += dragRise(speed / outside.soundSpeed);
        const double thrust = qS * c.drag / std::cos(a);
        result = {a, e / model.controlScale, thrust / model.weight(), c};
        if (qS * c.lift + thrust * std::sin(a) < model.weight()) low = a;
        else high = a;
    }
    return result;
}
} // namespace sim::aero
