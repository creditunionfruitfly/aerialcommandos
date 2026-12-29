#pragma once
#include "sim/flight.hpp"
#include <array>

namespace loofah {
struct Segment {
    unsigned ticks;
    sim::Input input;
};

// The 20-second Loofah recording, with the HUD-only actions removed.
inline constexpr std::array<Segment, 13> recording{{
    {60, {}}, {120, {.throttle = 1}}, {150, {.roll = 1}}, {60, {}},
    {45, {.pitch = 1}}, {105, {}}, {180, {.roll = -1, .throttle = 1}},
    {60, {}}, {45, {.pitch = -1}}, {135, {}}, {60, {.yaw = -1}}, {1, {}}, {179, {}}
}};
} // namespace loofah
