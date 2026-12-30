#include "physics.hpp"
#include "aero_data.hpp"
#include "air_data.hpp"
#include "autopilot.hpp"
#include "frames.hpp"
#include "handling.hpp"
#include "juice_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::physics {
namespace {
namespace h = handling;
using glm::dquat;
using glm::dvec3;
constexpr double rad = std::numbers::pi / 180;
constexpr double g = air_data::gravity_mps2;
constexpr dvec3 gravity{0, -g, 0};
constexpr double alphaMin = aero_data::alpha_deg_0 * rad;
constexpr double alphaMax = aero_data::alpha_deg_1 * rad;
constexpr double betaLimit = aero_data::beta_deg_1 * rad;

double limit(double value, double bound) { return std::clamp(value, -bound, bound); }
double safeFlow(double speed) { return std::max(speed, double(h::minimum_airflow_mps)); }

struct Flow {
    dvec3 local, normalized;
    double speed, alpha, beta, pressureArea, mach;
};

Flow sample(const Dynamics& body, const aero::Airframe& jet, const aero::Air& atmosphere, dvec3 wind) {
    const auto v = frames::toBody(body.attitude, body.velocity - wind);
    const double speed = glm::length(v);
    const double a = std::atan2(v.z, v.x);
    const double b = std::atan2(v.y, std::hypot(v.x, v.z));
    const dvec3 scaled = body.rates * dvec3(jet.span, jet.chord, jet.span) / (2 * safeFlow(speed));
    return {v, scaled, speed, a, b, .5 * atmosphere.density * speed * speed * jet.area,
            speed / atmosphere.soundSpeed};
}

void adjustForIncidence(aero::Coefficients& c, double alpha, double flap) {
    // Out of the measured interval the fit fades into a flat plate normal
    // to the wing. Derivatives used for damping stay at the nearest edge.
    const double influence = std::min(1.0, std::abs(alpha - std::clamp(alpha, alphaMin, alphaMax)) /
                                           (h::flat_plate_blend_deg * rad));
    const double normal = 2 * std::sin(alpha);
    c.lift = std::lerp(c.lift + flap * h::flap_lift, normal * std::cos(alpha), influence);
    c.drag = std::lerp(c.drag, normal * std::sin(alpha), influence);
}

aero::Coefficients coefficients(const State& s, const Flow& f, const aero::Airframe& jet, double height) {
    auto c = aero::fit(std::clamp(f.alpha, alphaMin, alphaMax), limit(f.beta, betaLimit), f.normalized,
                       {s.elevator * jet.controlScale, s.aileron * jet.controlScale, s.rudder * jet.controlScale});
    adjustForIncidence(c, f.alpha, s.flaps);
    const double ground = std::clamp(1 - height / jet.span, 0.0, 1.0);
    const double induced = std::max(0.0, c.drag - aero_data::theta[1]);
    c.drag = std::max(0.0, c.drag - h::ground_effect_reduction * ground * induced)
             + aero::dragRise(f.mach) + s.flaps * h::flap_drag + s.gear * h::gear_drag
             + s.airbrake * h::air_brake_drag;
    return c;
}

struct Forces {
    dvec3 localAcceleration, ratesDot;
    double load;
};

Forces forces(const Dynamics& body, const Flow& f, const aero::Airframe& jet,
              const aero::Coefficients& c, double thrust) {
    const double sa = std::sin(f.alpha), ca = std::cos(f.alpha);
    const double lift = f.pressureArea * c.lift, drag = f.pressureArea * c.drag;
    const dvec3 force{thrust - drag * ca + lift * sa, f.pressureArea * c.side, -lift * ca - drag * sa};
    const dvec3 moment = f.pressureArea * dvec3{jet.span * c.roll, jet.chord * c.pitch, jet.span * c.yaw};
    const auto gyro = glm::cross(body.rates, jet.momentum(body.rates));
    return {force / jet.mass + frames::toBody(body.attitude, gravity), jet.acceleration(moment - gyro),
            (lift + thrust * sa) / jet.weight()};
}

// The same pressure, controls and force curve are used by both modes. Invert
// the steady lift curve to obtain a load command limited by available airflow.
double incidence(double load, double gravityProjection, double pressureArea, double thrust, double speed,
                 const aero::Airframe& jet, double flap, double ceiling) {
    const double q = g * (load - gravityProjection) / safeFlow(speed);
    const double normalized = q * jet.chord / (2 * safeFlow(speed));
    double lo = -ceiling, hi = ceiling;
    // Bisection is insensitive to the change in derivative at the edge of the data.
    for (int i = 0; i < 30; ++i) {
        const double a = (lo + hi) * .5;
        const double actual = std::clamp(a, alphaMin, alphaMax);
        const double e = aero::elevatorFor(actual, normalized, 0);
        auto c = aero::fit(actual, 0, {0, normalized, 0}, {e});
        adjustForIncidence(c, a, flap);
        if (c.lift * pressureArea + thrust * std::sin(a) < load * jet.weight()) lo = a;
        else hi = a;
    }
    return (lo + hi) * .5;
}

void deflect(State& s, const Flow& f, const aero::Airframe& jet, const Forces& last,
             const pilot::Target& target, double thrust) {
    const auto rates = s.body.rates;
    const auto acc = last.localAcceleration;
    const double speed = safeFlow(f.speed);
    const double u = safeFlow(f.local.x), v = f.local.y, w = f.local.z;
    const double upper = (s.mode == Mode::sim ? h::limit_alpha_deg : h::easy_alpha_deg) * rad;
    const double wanted = incidence(target.load, std::cos(s.climb) * std::cos(s.bank), f.pressureArea, thrust, speed, jet, s.flaps, upper);

    // Differentiate atan2(w,u) and asin(v/V) in the rotating body. Subtract
    // the drift caused by gravity, translation and the other two rotations.
    const double drift = (u * (acc.z - rates.x * v) - w * (acc.x + rates.z * v)) / (u * u + w * w);
    const double q = limit(h::alpha_gain * (wanted - f.alpha) - drift, h::max_pitch_rate_dps * rad);
    const double speedDot = glm::dot(f.local, acc) / speed;
    const double yawDemand = (acc.y + rates.x * w - speedDot * v / speed
                              + h::beta_gain * (f.beta - target.slip) * std::hypot(u, w)) / u;
    const double r = limit(yawDemand, h::max_yaw_rate_dps * rad);
    double p = target.rollRate;
    if (s.mode == Mode::easy) {
        const double correction = std::tan(limit(s.pitch, h::max_bank_compensation_deg * rad)) *
                                  (rates.y * std::sin(s.bank) + rates.z * std::cos(s.bank));
        p = limit(p - correction, jet.rollRate);
    }

    const dvec3 desired = (dvec3{p, q, r} - rates) * dvec3(h::roll_gain, h::pitch_gain, h::yaw_gain);
    const dvec3 moment = jet.momentum(desired) + glm::cross(rates, jet.momentum(rates));
    const dvec3 lever{jet.span, jet.chord, jet.span};
    const auto control = aero::controlsFor(std::clamp(f.alpha, alphaMin, alphaMax), limit(f.beta, betaLimit),
                                          f.normalized, moment / (lever * std::max(1.0, f.pressureArea)), jet.controlScale);
    s.elevator = static_cast<float>(control.elevator);
    s.aileron = static_cast<float>(control.aileron);
    s.rudder = static_cast<float>(control.rudder);
}

void observe(State& s, const Flow& flow) {
    const auto orientation = frames::angles(s.body.attitude);
    s.velocity = glm::vec3(s.body.velocity);
    s.speed = static_cast<float>(flow.speed);
    s.heading = static_cast<float>(orientation.heading);
    s.pitch = static_cast<float>(orientation.pitch);
    s.bank = static_cast<float>(orientation.bank);
    s.climb = static_cast<float>(frames::elevation(s.body.velocity));
    s.alpha = static_cast<float>(flow.alpha);
    s.beta = static_cast<float>(flow.beta);
    s.mach = static_cast<float>(flow.mach);
    s.stall = s.mode == Mode::sim && s.alpha >= h::warn_alpha_deg * rad;
}

void move(State& s, dvec3 delta) {
    // Retain the part that didn't fit in the local float coordinates. A
    // floating-origin translation can change position without losing it.
    const dvec3 next = dvec3(s.position) + s.body.remainder + delta;
    s.position = glm::vec3(next);
    s.body.remainder = next - dvec3(s.position);
}

bool onStrip(const State& s, const Environment& env) {
    const glm::vec3 offset = s.position - env.runwayCenter;
    return std::abs(offset.x) <= runway::width_m / 2 && std::abs(offset.z) <= runway::length_m / 2;
}

void rescue(State& s) {
    ++s.discontinuities;
    s.bailed = true;
    s.grounded = s.landing = s.stall = false;
    s.speed = s.load = s.mach = 0;
    s.velocity = glm::vec3(0.f);
    s.body.velocity = s.body.rates = glm::dvec3(0.);
}

void rebound(State& s, float surface) {
    ++s.discontinuities;
    s.position.y = surface + easy::clearance_m;
    s.body.remainder.y = 0;
    s.bank = 0;
    s.climb = static_cast<float>(h::easy_recovery_pitch_deg * rad);
    s.speed = std::max(easy::slow_mps, s.speed * h::bounce_speed_fraction);
    s.grounded = s.landing = s.landed = s.stall = false;
    s.bounced = true;
    initialize(s);
    s.body.recovery = h::easy_recovery_s;
}

void contact(State& s, const Environment& env) {
    const bool strip = onStrip(s, env);
    const float surface = strip ? env.runwayCenter.y : env.ground;
    const double y = s.position.y - surface;
    const bool canRoll = strip && s.gear >= h::gear_safe && s.speed <= h::touchdown_max_mps &&
                         std::abs(s.bank) < h::touchdown_bank_deg * rad &&
                         std::abs(std::remainder(double(s.heading), std::numbers::pi)) < h::touchdown_heading_deg * rad &&
                         s.velocity.y >= -h::touchdown_sink_mps;
    if (canRoll && y <= runway::wheel_height_m && s.velocity.y <= 0) {
        s.position.y = surface + runway::wheel_height_m;
        s.body.remainder.y = 0;
        s.velocity.y = 0;
        s.body.velocity.y = 0;
        s.body.rates = glm::dvec3(0.);
        s.grounded = s.landed = true;
        s.body.departing = s.landing = false;
        s.climb = 0;
        return;
    }
    if (s.mode == Mode::sim && !env.noBail) {
        if (y <= runway::wheel_height_m) rescue(s);
    } else if (y <= runway::wheel_height_m ||
               (y <= easy::clearance_m && !s.body.departing && !s.landing && !canRoll)) {
        rebound(s, surface);
        if (env.noBail) s.bounced = false;
    }
}

void roll(State& s, const pilot::Target& target, const Environment& env, const aero::Airframe& jet,
          const aero::Air& air, double thrust, double dt) {
    auto& body = s.body;
    const double turn = body.stick.z + (s.mode == Mode::easy ? body.stick.y : 0);
    const double rolling = std::hypot(body.velocity.x, body.velocity.z);
    const double steerRate = rad * h::steer_dps * std::min(1.0, rolling / h::steer_decay_mps) /
                             (1 + rolling / h::steer_decay_mps);
    double steering = limit(turn, 1) * steerRate;
    if (s.landed && !body.departing && s.mode == Mode::easy) {
        // Straighten the nose after crabbing into the wind. Steering is a
        // contact force, so only ground speed contributes to its authority.
        const double offset = s.position.x - env.runwayCenter.x;
        const double distance = std::max(double(runway::width_m), rolling * h::rollout_ahead_s);
        steering = limit((std::atan2(-offset, distance) - s.heading) * h::rollout_gain, steerRate);
    }
    const double heading = s.heading + steering * dt;
    const double request = s.mode == Mode::easy && body.departing ? 1 : std::max(0.0, body.stick.x);
    const double rotation = s.speed < h::rotation_mps ? 0 : h::rotation_deg * rad * request;
    const double pitch = s.pitch + limit(rotation - s.pitch, h::rotation_dps * rad * dt);
    body.attitude = frames::attitude(heading, pitch, 0);
    const auto flow = sample(body, jet, air, env.wind);
    s.elevator = static_cast<float>(aero::elevatorFor(pitch, 0, 0) / jet.controlScale);
    const auto c = coefficients(s, flow, jet, 0);
    const double lift = c.lift * flow.pressureArea + thrust * std::sin(pitch);
    const double braking = (h::ground_roll + h::ground_brake * target.speedBrake) * std::max(0.0, jet.weight() - lift);
    const double acc = (thrust * std::cos(pitch) - c.drag * flow.pressureArea - braking) / jet.mass;
    const double speed = std::max(0.0, rolling + acc * dt);
    body.velocity = frames::toWorld(frames::attitude(heading, 0, 0), {speed, 0, 0});
    move(s, body.velocity * dt);
    s.position.y = env.runwayCenter.y + runway::wheel_height_m;
    observe(s, sample(body, jet, air, env.wind));
    s.load = 1;
    if (lift >= jet.weight() * h::release_lift_ratio && pitch > 0) {
        s.grounded = s.landed = false;
        s.liftedOff = true;
        body.departing = true;
    } else if (!onStrip(s, env)) {
        if (s.mode == Mode::sim && !env.noBail) rescue(s);
        else rebound(s, env.ground);
    }
}

// Both control modes keep a clear course through scenery. Check the actual
// flight path, including vertical velocity. A level path through an open span
// remains flyable. The scenery test never treats the runway as an obstacle.
bool lookAhead(State& s, const Environment& env) {
    auto& b = s.body;
    b.guard = std::max(0., b.guard - tick);
    if (s.grounded || s.bailed) return false;
    const double sink = std::max(0., -double(s.velocity.y));
    const double margin = h::water_response_s * sink + sink * sink / (2 * g * (h::pull_g - 1));
    const bool low = env.noBail && s.position.y - env.ground <= easy::clearance_m + margin;
    const auto start = s.position + (runway::center - env.runwayCenter);
    const auto path = s.velocity * h::obstacle_look_s;
    const bool blocked = env.obstacle && env.obstacle(start, start + path, h::obstacle_radius_m);
    if (blocked || low) {
        b.guard = h::obstacle_hold_s;
        b.escape = h::obstacle_climb_deg * rad;
        s.landing = false;
        // If an upward path would meet a ceiling, level off below it.
        const auto level = start + glm::vec3(path.x, 0, path.z);
        if (blocked && !low && path.y > 0 && !env.obstacle(start, level, h::obstacle_radius_m))
            b.escape = 0;
    } else {
        b.clearing = false;
    }
    return blocked;
}

// The predictive assist normally steers clear. A restart beside a wall or a
// last-instant turn can leave less than one tick. Keep the last clear centre
// and turn out once, without placing an effect on the scenery.
void turnAway(State& s, glm::vec3 previous, const Environment& env) {
    if (s.body.clearing || s.bailed || s.grounded) return;
    const auto offset = runway::center - env.runwayCenter;
    const auto end = s.position + offset + forward(s.heading, s.pitch) * h::obstacle_nose_m;
    if (!env.obstacle(previous + offset, end, h::obstacle_radius_m)) return;
    ++s.discontinuities;
    s.position = previous;
    s.heading = std::remainder(s.heading + std::numbers::pi_v<float>, 2 * std::numbers::pi_v<float>);
    s.climb = static_cast<float>(h::easy_recovery_pitch_deg * rad);
    s.bank = 0;
    s.speed = std::max(s.speed, easy::slow_mps);
    initialize(s);
    s.body.clearing = true;
    s.body.guard = h::obstacle_hold_s;
    s.body.escape = h::obstacle_climb_deg * rad;
}

void advance(State& s, const Input& input, const Environment& env, double dt) {
    auto& body = s.body;
    const auto& jet = aero::airframe(s.jet);
    const auto air = aero::air(s.position.y);
    const double height = s.position.y - env.ground;
    const auto flow = sample(body, jet, air, env.wind);
    const auto previous = coefficients(s, flow, jet, height);
    const double available = aero::dryThrust(jet, air.density) * (1 - s.intake * juice_data::intake_loss);
    const auto target = pilot::guide(s, input, env, previous.drag * flow.pressureArea, flow.pressureArea, available, dt);
    const double thrust = available * aero::thrustRatio(target.lever);
    if (s.grounded) {
        roll(s, target, env, jet, air, thrust, dt);
        return;
    }
    const auto last = forces(body, flow, jet, previous, thrust);
    deflect(s, flow, jet, last, target, thrust);
    const auto initial = forces(body, flow, jet, coefficients(s, flow, jet, height), thrust);

    // Explicit midpoint for both linear and angular motion. The surfaces
    // are held for this substep while the dynamic pressure and rates evolve.
    Dynamics mid = body;
    mid.velocity += frames::toWorld(body.attitude, initial.localAcceleration) * (dt * .5);
    mid.rates += initial.ratesDot * (dt * .5);
    mid.attitude = frames::rotate(body.attitude, body.rates, dt * .5);
    const auto center = sample(mid, jet, air, env.wind);
    const auto applied = forces(mid, center, jet, coefficients(s, center, jet, height), thrust);
    move(s, mid.velocity * dt);
    body.velocity += frames::toWorld(mid.attitude, applied.localAcceleration) * dt;
    body.attitude = frames::rotate(body.attitude, mid.rates, dt);
    body.rates += applied.ratesDot * dt;
    const dvec3 relative = body.velocity - dvec3(env.wind);
    const double speed = glm::length(relative);
    if (speed > h::max_mach * air.soundSpeed)
        body.velocity = dvec3(env.wind) + relative * (h::max_mach * air.soundSpeed / speed);
    s.load = static_cast<float>(applied.load);
    if (s.mode == Mode::sim && s.load >= h::high_g_threshold) s.highGSeconds += static_cast<float>(dt);
    else s.highGSeconds = 0;
    observe(s, sample(body, jet, air, env.wind));
    contact(s, env);
}
} // namespace

void release(State& s) { rescue(s); }

void initialize(State& s) {
    auto& body = s.body;
    const auto& jet = aero::airframe(s.jet);
    const auto air = aero::air(s.position.y);
    body = {};
    body.ready = true;
    body.gearTarget = s.gear;
    body.flapTarget = s.flaps;
    if (s.grounded) {
        body.attitude = frames::attitude(s.heading, 0, 0);
        s.velocity = glm::vec3(0.f);
        return;
    }
    s.speed = std::max(s.speed, h::minimum_airflow_mps);
    const double area = .5 * air.density * s.speed * s.speed * jet.area;
    const auto trim = aero::trim(s.jet, s.speed, s.position.y);
    double thrust = trim.thrustRatio * jet.weight(), alpha = trim.alpha;
    if (s.flaps != 0 || s.gear != 0 || s.climb != 0) {
        // Trim an equipped approach including the downhill weight component.
        for (int i = 0; i < 4; ++i) {
            alpha = incidence(std::cos(s.climb), std::cos(s.climb), area, thrust, s.speed, jet,
                              s.flaps, h::limit_alpha_deg * rad);
            const auto fit = aero::fit(alpha, 0, glm::dvec3(0.), {aero::elevatorFor(alpha, 0, 0)});
            thrust = (area * (fit.drag + s.gear * h::gear_drag + s.flaps * h::flap_drag)
                      + jet.weight() * std::sin(s.climb)) / std::cos(alpha);
        }
    }
    body.power = aero::leverForRatio(thrust / aero::dryThrust(jet, air.density));
    s.throttle = static_cast<float>(body.power);
    s.elevator = static_cast<float>(aero::elevatorFor(alpha, 0, 0) / jet.controlScale);
    body.velocity = frames::toWorld(frames::attitude(s.heading, s.climb, 0), {s.speed, 0, 0});
    body.attitude = frames::attitude(s.heading, s.climb + alpha, s.bank);
    observe(s, sample(body, jet, air, glm::dvec3(0.)));
}

void integrate(State& s, const Input& input, const Environment& env, int subdivisions) {
    if (!s.body.ready) initialize(s);
    s.liftedOff = s.bounced = false;
    pilot::commands(s, input, env);
    const auto previous = s.position;
    const bool blocked = lookAhead(s, env);
    const double dt = 1.0 / (double(easy::tick_hz) * subdivisions);
    for (int i = 0; i < subdivisions && !s.bailed; ++i) advance(s, input, env, dt);
    if (blocked) turnAway(s, previous, env);
    ++s.ticks;
}
} // namespace sim::physics
