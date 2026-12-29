#include "loofah.hpp"
#include "replay_data.hpp"
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
using namespace sim;

bool recorded() {
    State s;
    for (const auto& segment : loofah::recording)
        for (unsigned i = 0; i < segment.ticks; ++i)
            step(s, segment.input);
    const float metres = glm::length(s.position - replay_data::position);
    const glm::vec3 attitude{s.heading, s.pitch, s.bank};
    const float degrees = glm::length(attitude - replay_data::heading_pitch_bank_rad) *
                          (180 / std::numbers::pi_v<float>);
    std::printf("Recorded flight at %.8f %.8f %.8f, error %.8f m %.8f deg\n",
                s.position.x, s.position.y, s.position.z, metres, degrees);
    return metres <= replay_data::distance_tolerance_m && degrees <= replay_data::angular_tolerance_deg;
}

bool longFlight(Mode mode, Jet jet) {
    auto s = airStart(mode, {0, easy::start_height_m, 0}, 0, easy::cruise_mps, jet);
    const auto start = glm::dvec3(s.position);
    constexpr double seconds = replay_data::duration_minutes * 60;
    constexpr auto duration = static_cast<int>(seconds * easy::tick_hz);
    glm::vec3 origin{};
    Environment world;
    int shifts = 0;
    for (int i = 0; i < duration; ++i) {
        auto previous = s;
        step(s, {}, world);
        if (std::abs(s.position.z) >= replay_data::origin_threshold_m) {
            const glm::vec3 offset{0, 0, std::round(s.position.z)};
            previous.position -= offset;
            s.position -= offset;
            world.runwayCenter -= offset;
            origin += offset;
            ++shifts;
        }
        const auto mid = interpolate(previous, s, .5f);
        const float distance = glm::length(mid.position - previous.position);
        if (!(std::abs(distance - easy::cruise_mps * tick * .5f) < .001f) || s.bailed || s.bounced) {
            std::fprintf(stderr, "Discontinuity at tick %d\n", i);
            return false;
        }
    }
    const auto displacement = glm::dvec3(origin) + glm::dvec3(s.position) - start;
    const double drift = glm::length(displacement + glm::dvec3{0, 0, easy::cruise_mps * seconds});
    std::printf("Jet %d mode %d: %.3f km, %d shifts, %.4f m drift\n", static_cast<int>(jet),
                static_cast<int>(mode), -displacement.z / 1000, shifts, drift);
    return shifts > 0 && drift < 1;
}
} // namespace

int main() {
    bool ok = recorded();
    for (const auto jet : {Jet::tangent, Jet::pulpWagon, Jet::zephyrPeel})
        for (const auto mode : {Mode::easy, Mode::sim}) ok &= longFlight(mode, jet);
    return ok ? 0 : 1;
}
