#pragma once
#include "flight.hpp"

namespace sim::physics {
void initialize(State& flight);
void release(State& flight);
// One call models exactly one 60 Hz tick. Subdivision is exposed for the
// convergence test only. Normal gameplay always calls sim::step.
void integrate(State& flight, const Input& input, const Environment& world, int subdivisions);
} // namespace sim::physics
