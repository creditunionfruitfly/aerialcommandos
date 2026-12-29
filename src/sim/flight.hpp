#pragma once
#include "easy.hpp"
#include <cstdint>
#include <glm/vec3.hpp>

namespace sim {
inline constexpr float tick = 1.f / easy::tick_hz;

struct Input {
    float pitch{}, roll{}, yaw{}, throttle{}; // Normalized [-1, 1]. Positive pulls up, banks right, turns right, boosts.
    bool brakes{};
    bool operator==(const Input&) const = default;
};

struct State {
    glm::vec3 position{0, easy::start_height_m, 0}; // East, height, south (m).
    float speed = easy::cruise_mps;
    float heading{}, climb{}, bank{}; // Radians clockwise from north, nose up, right wing down.
    float throttle = easy::cruise_throttle;
    std::uint64_t ticks{};
    bool operator==(const State&) const = default;
};

// Only step advances the flight. Presentation can sample between two completed ticks.
void step(State& flight, const Input& input);
State interpolate(const State& previous, const State& current, float fraction);
glm::vec3 forward(float heading, float climb);
} // namespace sim
