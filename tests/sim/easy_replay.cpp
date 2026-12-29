#include "sim/flight.hpp"
#include "../replay/loofah.hpp"
#include <cmath>
#include <iostream>
#include <numbers>
#include <vector>

namespace {
std::vector<sim::State> replay() {
    sim::State state;
    std::vector<sim::State> trace;
    for (const auto& segment : loofah::recording)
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
    ok &= check(std::abs(first.back().bank) < .001f && std::abs(first.back().climb) < .001f, "Easy should level off");
    const auto saved = first;
    const auto mid = sim::interpolate(first[0], first[1], .5f);
    ok &= check(first == saved && mid.position.z < first[0].position.z && mid.position.z > first[1].position.z,
                "Interpolation changed the simulation or missed the interval");
    const float pi = std::numbers::pi_v<float>;
    const auto wrap = sim::interpolate({.heading = pi - .01f}, {.heading = -pi + .01f}, .5f);
    ok &= check(std::abs(wrap.heading - pi) < .0001f, "Heading crossed the long way");
    sim::State dive;
    int bounces = 0;
    for (int i = 0; i < 600; ++i) {
        const bool recovering = dive.bounced;
        sim::step(dive, {.pitch = -1, .brakes = true});
        bounces += dive.bounced ? 1 : 0;
        ok &= check(!dive.bounced || !recovering, "Repeated bounce on the same contact");
        ok &= check(dive.position.y >= easy::sea_m + easy::clearance_m, "Flew through the sea");
    }
    ok &= check(bounces > 0 && !dive.bailed && dive.speed < easy::cruise_mps, "Easy impact or braking failed");
    sim::State slow;
    for (int i = 0; i < 1800; ++i) sim::step(slow, {.throttle = -1});
    ok &= check(std::abs(slow.speed - easy::slow_mps) < .5f, "Slow flight never settled");
    for (int i = 0; i < 1800; ++i) sim::step(slow, {});
    ok &= check(std::abs(slow.speed - easy::cruise_mps) < .5f, "Cruise did not resume");
    return ok ? 0 : 1;
}
