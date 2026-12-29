#include "sim/flight.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <numbers>
#include <vector>

namespace {
struct Segment {
    unsigned ticks;
    sim::Input input;
};

// The 20-second Loofah recording, with the HUD-only actions removed.
constexpr std::array<Segment, 13> recording{{
    {60, {}}, {120, {.throttle = 1}}, {150, {.roll = 1}}, {60, {}},
    {45, {.pitch = 1}}, {105, {}}, {180, {.roll = -1, .throttle = 1}},
    {60, {}}, {45, {.pitch = -1}}, {135, {}}, {60, {.yaw = -1}}, {1, {}}, {179, {}}
}};

std::vector<sim::State> replay() {
    sim::State state;
    std::vector<sim::State> trace;
    for (const auto& segment : recording)
        for (unsigned i = 0; i < segment.ticks; ++i) {
            sim::step(state, segment.input);
            trace.push_back(state);
        }
    return trace;
}

bool check(bool ok, const char* message) {
    if (!ok) std::cerr << message << '\n';
    return ok;
}
} // namespace

int main() {
    const auto first = replay();
    bool ok = check(first == replay(), "Recorded flight diverged");
    ok &= check(first.size() == 1200 && first.back().ticks == 1200 && easy::tick_hz == 60, "Wrong duration");
    ok &= check(std::abs(first[59].position.z + easy::cruise_mps) < .001f, "North is -Z, in metres");
    ok &= check(first[179].speed > easy::cruise_mps && first[329].bank > 0, "Boost or right bank failed");
    ok &= check(first[434].position.y > easy::start_height_m && first[719].bank < 0, "Climb or left bank failed");
    ok &= check(first.back().bank == 0 && first.back().climb == 0, "Easy should level off");
    const auto saved = first;
    const auto mid = sim::interpolate(first[0], first[1], .5f);
    ok &= check(first == saved && mid.position.z < first[0].position.z && mid.position.z > first[1].position.z,
                "Interpolation changed the simulation or missed the interval");
    const float pi = std::numbers::pi_v<float>;
    const auto wrap = sim::interpolate({.heading = pi - .01f}, {.heading = -pi + .01f}, .5f);
    ok &= check(std::abs(wrap.heading - pi) < .0001f, "Heading crossed the long way");
    sim::State dive;
    for (int i = 0; i < 600; ++i) {
        sim::step(dive, {.pitch = -1, .brakes = true});
        ok &= check(dive.position.y >= easy::sea_m + easy::clearance_m, "Flew through the sea");
    }
    ok &= check(dive.speed == easy::slow_mps, "Brakes did not reach slow speed");
    return ok ? 0 : 1;
}
