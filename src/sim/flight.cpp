#include "flight.hpp"
#include "feel.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <glm/trigonometric.hpp>

namespace sim {
namespace {
constexpr float circle = 2 * std::numbers::pi_v<float>;
float approach(float from, float to, float amount) {
    return from + std::clamp(to - from, -amount, amount);
}

// Temporary Easy controller. The aerodynamic solver can replace this without changing the tick or input format.
void advance(State& s, const Input& in, float dt) {
    using namespace easy;
    const float lever = in.brakes ? -1.f : in.throttle;
    const float power = std::lerp(cruise_throttle, lever > 0 ? 1.f : 0.f, std::abs(lever));
    s.throttle = approach(s.throttle, power, dt / (lever == 0 ? feel::key_release_s : feel::key_attack_s));
    const float speed = s.throttle < cruise_throttle
        ? std::lerp(slow_mps, cruise_mps, s.throttle / cruise_throttle)
        : std::lerp(cruise_mps, boost_mps, (s.throttle - cruise_throttle) / (1 - cruise_throttle));
    s.speed = approach(s.speed, speed, acceleration_mps2 * dt);
    s.bank = approach(s.bank, glm::radians(bank_limit_deg * in.roll), glm::radians(roll_dps) * dt);
    s.climb = approach(s.climb, glm::radians(climb_limit_deg * in.pitch), glm::radians(pitch_dps) * dt);
    const float turn = turn_dps * s.bank / glm::radians(bank_limit_deg) + nudge_dps * in.yaw;
    s.heading = std::remainder(s.heading + glm::radians(turn) * dt, circle);
    s.position += forward(s.heading, s.climb) * (s.speed * dt);
    if (s.position.y < sea_m + clearance_m) {
        s.position.y = sea_m + clearance_m;
        s.climb = std::abs(s.climb);
    }
}
} // namespace

glm::vec3 forward(float heading, float climb) {
    return {std::sin(heading) * std::cos(climb), std::sin(climb), -std::cos(heading) * std::cos(climb)};
}

void step(State& flight, const Input& input) {
    for (int i = 0; i < int(easy::substeps); ++i)
        advance(flight, input, tick / easy::substeps);
    ++flight.ticks;
}

State interpolate(const State& a, const State& b, float t) {
    State out = b;
    out.position = a.position + (b.position - a.position) * t;
    out.heading = a.heading + std::remainder(b.heading - a.heading, circle) * t;
    out.bank = std::lerp(a.bank, b.bank, t);
    out.climb = std::lerp(a.climb, b.climb, t);
    out.speed = std::lerp(a.speed, b.speed, t);
    out.throttle = std::lerp(a.throttle, b.throttle, t);
    return out;
}
} // namespace sim
