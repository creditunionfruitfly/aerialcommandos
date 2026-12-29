#include "flight.hpp"
#include "frames.hpp"
#include "handling.hpp"
#include "physics.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim {
glm::vec3 forward(float heading, float climb) {
    return {std::sin(heading) * std::cos(climb), std::sin(climb), -std::cos(heading) * std::cos(climb)};
}

State airStart(Mode mode, glm::vec3 position, float heading, float speed, Jet jet) {
    State s;
    s.position = position;
    s.heading = heading;
    s.speed = speed;
    s.mode = mode;
    s.jet = jet;
    physics::initialize(s);
    return s;
}

State onRunway(Mode mode, Jet jet) {
    State s;
    s.mode = mode;
    s.jet = jet;
    s.grounded = true;
    s.position = runway::center + glm::vec3(0, runway::wheel_height_m, runway::spawn_south_m);
    s.speed = s.throttle = 0;
    s.gear = 1;
    s.flaps = handling::takeoff_flaps;
    physics::initialize(s);
    return s;
}

State approach(Mode mode, Jet jet) {
    State s;
    s.mode = mode;
    s.jet = jet;
    s.position = runway::approach;
    s.gear = s.flaps = 1;
    s.landing = mode == Mode::easy;
    s.speed = handling::approach_mps;
    s.climb = -std::atan2(s.position.y - runway::center.y - runway::wheel_height_m,
                          s.position.z - runway::center.z - handling::touchdown_south_m);
    physics::initialize(s);
    return s;
}

void step(State& flight, const Input& input, const Environment& world) {
    physics::integrate(flight, input, world, static_cast<int>(easy::substeps));
}

State interpolate(const State& a, const State& b, float fraction) {
    State out = b;
    const auto blend = [fraction](float x, float y) { return std::lerp(x, y, fraction); };
    const auto angle = [fraction](float x, float y) {
        return x + std::remainder(y - x, 2 * std::numbers::pi_v<float>) * fraction;
    };
    out.position = a.position + (b.position - a.position) * fraction;
    out.velocity = a.velocity + (b.velocity - a.velocity) * fraction;
    out.speed = blend(a.speed, b.speed);
    out.heading = angle(a.heading, b.heading);
    out.climb = angle(a.climb, b.climb);
    out.pitch = angle(a.pitch, b.pitch);
    out.bank = angle(a.bank, b.bank);
    out.throttle = blend(a.throttle, b.throttle);
    out.alpha = blend(a.alpha, b.alpha);
    out.beta = blend(a.beta, b.beta);
    out.load = blend(a.load, b.load);
    out.mach = blend(a.mach, b.mach);
    out.gear = blend(a.gear, b.gear);
    out.flaps = blend(a.flaps, b.flaps);
    out.trim = blend(a.trim, b.trim);
    out.elevator = blend(a.elevator, b.elevator);
    out.aileron = blend(a.aileron, b.aileron);
    out.rudder = blend(a.rudder, b.rudder);
    out.airbrake = blend(a.airbrake, b.airbrake);
    if (a.body.ready && b.body.ready) {
        out.body.attitude = glm::slerp(a.body.attitude, b.body.attitude, double(fraction));
        // A loop can take both heading and bank through a 180 degree change
        // in one tick. Interpolate the full attitude through that singularity.
        const auto orientation = frames::angles(out.body.attitude);
        out.heading = static_cast<float>(orientation.heading);
        out.pitch = static_cast<float>(orientation.pitch);
        out.bank = static_cast<float>(orientation.bank);
    }
    return out;
}
} // namespace sim
