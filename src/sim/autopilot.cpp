#include "autopilot.hpp"
#include "air_data.hpp"
#include "feel.hpp"
#include "handling.hpp"
#include "juice_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::pilot {
namespace {
namespace h = handling;
constexpr double rad = std::numbers::pi / 180;
constexpr double g = air_data::gravity_mps2;
double limited(double value, double limit = 1) {
    return std::clamp(value, -limit, limit);
}
double ramp(double current, double target, double maxChange) {
    return current + limited(target - current, maxChange);
}
double axis(double current, float target, double dt) {
    const bool released = std::abs(target) < std::abs(current);
    return ramp(current, limited(target), dt / (released ? feel::key_release_s : feel::key_attack_s));
}

struct Path {
    double bank, angle, speed;
};

Path finalApproach(const State& s, const Environment& env) {
    const glm::dvec3 local = s.position - env.runwayCenter;
    const glm::dvec3 marker = runway::approach - runway::center;
    const double ahead = std::max(double(h::approach_mps), double(s.speed)) * h::approach_ahead_s;
    // Track cross-runway displacement and actual ground drift. Damping the
    // latter also lets the pilot land with a crosswind without steering at
    // a point directly under the nose.
    const double omega = h::approach_lateral_rate;
    const double intercept = limited(std::atan2(-omega * local.x, 2 * h::approach_damping * s.speed),
                                     h::approach_intercept_deg * rad);
    const double track = std::atan2(s.velocity.x, -s.velocity.z);
    const double lateral = 2 * omega * h::approach_damping * s.speed *
                           std::remainder(intercept - track, 2 * std::numbers::pi);
    const double bank = limited(std::atan2(lateral, g), h::approach_bank_deg * rad);

    // Follow the line from the gate to the touchdown marks. Taper the sink
    // rate at wheel height instead of steering at the middle of the runway.
    const double height = local.y - runway::wheel_height_m;
    const double slope = (marker.y - runway::wheel_height_m) / (marker.z - h::touchdown_south_m);
    const double along = local.z - h::touchdown_south_m;
    double rate = slope * s.velocity.z + h::approach_sink_gain * (along * slope - height);
    if (std::abs(local.x) > runway::width_m / 4 || std::abs(s.bank) > h::touchdown_bank_deg * rad)
        rate = std::max(rate, h::approach_sink_gain * (h::flare_height_m - height));
    if (height < h::flare_height_m)
        rate = std::max(rate, -(h::flare_floor_mps + h::flare_rate * height));
    const double path = std::clamp(rate / std::max(h::minimum_airflow_mps, s.speed),
                                   double(h::approach_slope_min), double(h::approach_slope_max));
    // Bleed excess speed early while leaving enough room to fly the flare.
    const double distance = std::max(0.0, along - ahead);
    const double goal = std::sqrt(h::approach_mps * h::approach_mps + 2 * h::approach_slowdown * distance);
    return {bank, std::asin(path), std::clamp(double(s.speed), double(h::approach_mps), goal)};
}

Path easyPath(const State& s, const Input& input, const Environment& env) {
    if (s.body.guard > 0) return {0, s.body.escape, easy::cruise_mps};
    if (s.landing) return finalApproach(s, env);
    const auto axes = s.body.stick;
    const double command = input.brakes ? -1.0 : limited(input.throttle);
    const double target = std::lerp(double(easy::cruise_mps),
                                    double(command > 0 ? easy::boost_mps : easy::slow_mps), std::abs(command));
    const double margin = std::clamp(double((s.speed - h::easy_minimum_mps) / h::easy_climb_speed_margin_mps), 0.0, 1.0);
    const double bank = axes.y * easy::bank_limit_deg * rad;
    const double climb = axes.x * easy::climb_limit_deg * rad;
    if (s.body.recovery > 0) return {0, h::easy_recovery_pitch_deg * rad, easy::cruise_mps};
    if (s.body.departing) return {bank * margin, std::max(h::takeoff_climb_deg * rad, climb * margin), target};
    return {bank, std::min(climb, margin * easy::climb_limit_deg * rad), target};
}
} // namespace

void commands(State& s, const Input& input, const Environment& env) {
    auto& body = s.body;
    if (input.reset) s.trim = 0;
    if (s.mode == Mode::sim) {
        s.landing = false;
        if (input.gear && !s.grounded) body.gearTarget = 1 - body.gearTarget;
        body.flapTarget = std::clamp(body.flapTarget + static_cast<double>(std::clamp(input.flaps, -1, 1)) * h::flap_step, 0.0, 1.0);
        s.trim = std::clamp(s.trim + static_cast<float>(std::clamp(input.trim, -1, 1)) * h::trim_step_g,
                            -h::trim_max_g, h::trim_max_g);
        return;
    }
    s.trim = 0;
    if (s.grounded || body.departing || body.recovery > 0) return;
    const glm::vec3 local = s.position - env.runwayCenter;
    const glm::vec3 gate = runway::approach - runway::center;
    const bool aligned = std::abs(s.heading) < h::approach_heading_deg * rad;
    const bool crossing = std::abs(local.z - gate.z) < h::approach_depth_m &&
                          std::abs(local.x - gate.x) < h::approach_width_m &&
                          std::abs(local.y - gate.y) < h::approach_height_m;
    const bool requested = (input.gear || input.land) && local.z > runway::length_m / 2 &&
                           std::abs(local.x) < local.z;
    if (aligned && (crossing || requested)) s.landing = true;
    if (std::max({std::abs(input.roll), std::abs(input.pitch), input.throttle}) > h::abort_input)
        s.landing = false;
}

Target guide(State& s, const Input& input, const Environment& env,
             double drag, double pressureArea, double thrustAvailable, double dt) {
    auto& body = s.body;
    body.recovery = std::max(0.0, body.recovery - dt);
    auto& stick = body.stick;
    stick = {axis(stick.x, input.pitch, dt), axis(stick.y, input.roll, dt), axis(stick.z, input.yaw, dt)};
    const auto& jet = aero::airframe(s.jet);
    double lever = s.throttle, brake = input.brakes ? 1 : 0;
    double load = 1 + s.trim + stick.x * (stick.x > 0 ? h::pull_g - 1 : 1 - h::push_g);
    double rollRate = stick.y * jet.rollRate;
    double slip = -stick.z * h::slip_deg * rad;
    if (s.mode == Mode::easy || body.guard > 0) {
        if (s.grounded) {
            if (input.throttle > 0) body.departing = true;
            const bool launch = body.departing && !input.brakes;
            lever = launch ? 1 : 0;
            brake = launch ? 0 : 1;
            body.gearTarget = 1;
            body.flapTarget = h::takeoff_flaps;
        } else {
            const double height = s.position.y - env.ground;
            if (height > h::auto_flaps_m) body.departing = false;
            if (s.mode == Mode::easy) {
                body.gearTarget = (s.landing || (body.departing && height < h::auto_gear_m)) ? 1 : 0;
                body.flapTarget = s.landing ? 1 : body.departing ? h::takeoff_flaps : 0;
            }
            const Path path = easyPath(s, input, env);
            // Leave lift in reserve to arrest a descent. At high altitude or
            // low speed a full bank could otherwise become a descending spiral.
            constexpr double alpha = h::easy_alpha_deg * rad;
            const double liftLimit = aero::fit(alpha, 0, glm::dvec3(0.), {aero::elevatorFor(alpha, 0, 0)}).lift;
            const double available = (liftLimit + h::flap_lift * s.flaps) * pressureArea / jet.weight();
            const double safeBank = std::acos(std::min(1.0, h::turn_reserve_g / std::max(available, 1.0)));
            const double fade = std::clamp((std::abs(s.climb) / rad - h::climb_bank_fade_deg) /
                                            h::bank_fade_deg, 0.0, 1.0);
            const double bankLimit = std::min(safeBank, rad * easy::bank_limit_deg * (1 - fade));
            const double goal = limited(path.bank, bankLimit);
            const double rateLimit = easy::roll_dps * rad;
            const double climbLimit = (easy::climb_limit_deg - h::climb_reserve_deg) * rad;
            const double climbError = limited(path.angle, climbLimit) - s.climb;
            const double lift = std::cos(s.climb) + s.speed * h::climb_gain * climbError / g;
            load = lift / std::max(double(std::cos(s.bank)), std::cos(easy::bank_limit_deg * rad));
            // A negative load reverses a banked turn. Preserve left/right
            // steering while diving, then allow the full push wings-level.
            const double turning = std::min(1.0, std::abs(s.bank) / (h::dive_bank_deg * rad));
            load = std::max(load, std::lerp(double(h::push_g), double(h::easy_turn_min_g), turning));
            rollRate = limited(h::bank_gain * std::remainder(goal - s.bank, 2 * std::numbers::pi), rateLimit);
            slip = s.landing ? 0 : -stick.z * h::easy_slip_deg * rad;
            const double speedError = path.speed - s.speed;
            const double demand = drag + jet.mass * (g * std::sin(s.climb) + h::speed_gain * speedError);
            lever = aero::leverForRatio(demand / std::max(1.0, thrustAvailable * std::cos(s.alpha)));
            if ((speedError < -h::auto_brake_error_mps && lever == 0) || input.brakes) brake = 1;
        }
        s.throttle = static_cast<float>(ramp(s.throttle, lever, dt / h::thrust_response_s));
        body.power = s.throttle;
    } else {
        lever = std::clamp(lever + limited(input.throttle) * dt / h::throttle_travel_s, 0.0, 1.0);
        s.throttle = static_cast<float>(lever);
        body.power = ramp(body.power, lever, dt / h::thrust_response_s);
    }
    s.gear = static_cast<float>(ramp(s.gear, body.gearTarget, dt / h::gear_travel_s));
    const double travel = std::lerp(1.f, juice_data::jammed_travel, s.flapJam);
    s.flaps = static_cast<float>(ramp(s.flaps, body.flapTarget, dt * travel / h::flap_travel_s));
    s.airbrake = static_cast<float>(ramp(s.airbrake, brake, dt / h::brake_travel_s));
    return {std::clamp(load, double(h::push_g), double(h::pull_g)), rollRate, slip, body.power, brake};
}
} // namespace sim::pilot
