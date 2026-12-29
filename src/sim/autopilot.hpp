#pragma once
#include "flight.hpp"

namespace sim::pilot {
struct Target {
    double load, rollRate, slip, lever, speedBrake;
};

// Gear, trim and approach are edge-triggered once per tick. The remaining
// controls are sampled at each physics substep.
void commands(State& state, const Input& input, const Environment& env);
Target guide(State& state, const Input& input, const Environment& env,
             double drag, double pressureArea, double thrustAvailable, double dt);
} // namespace sim::pilot
