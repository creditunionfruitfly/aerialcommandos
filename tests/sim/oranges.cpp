#include "sim/fruit.hpp"
#include "air_data.hpp"
#include "guns_data.hpp"
#include "orange_data.hpp"
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
namespace orange = orange_data;

bool drop(bool small) {
    const glm::vec3 position{0, orange::drop_height_m, 0};
    const glm::vec3 speed{0, 0, -orange::drop_speed_mps};
    const auto path = sim::fruit::preview(position, speed, {}, {}, small);
    std::printf("%s fruit travels %.2f m in %.3f s\n", small ? "Small" : "Jumbo", -path.position.z, path.seconds);
    const auto expected = small ? orange::small_range_m : orange::check_range_m;
    if (!path.valid || std::abs(path.position.z + expected) > 5 || std::abs(path.position.y) > .001f)
        return false;
    if (!small && std::abs(path.seconds - orange::check_time_s) > .1f) return false;

    // Compare the accelerated HUD path against the simulation at its normal tick.
    auto actual = position, velocity = speed;
    for (int i = 0; i < static_cast<int>(orange::max_fall_s * easy::tick_hz); ++i) {
        sim::fruit::fall(actual, velocity, glm::vec3(0.f), sim::tick, small);
        if (actual.y <= 0) return std::abs(actual.z - path.position.z) < 2;
    }
    return false;
}

bool aim() {
    auto pilot = sim::airStart(sim::Mode::easy, {0, 250, 0});
    sim::Advisory hud;
    hud.lead = {300, 250, -650};
    hud.hasLead = true;
    const auto nose = sim::forward(pilot.heading, pilot.pitch);
    auto shot = sim::fruit::launch(pilot, hud) - pilot.velocity;
    const float degrees = std::acos(glm::dot(glm::normalize(shot), nose)) * 180 / std::numbers::pi_v<float>;
    if (std::abs(degrees - guns_data::assist_deg) > .01f || shot.x <= 0) return false;
    pilot.mode = sim::Mode::sim;
    shot = sim::fruit::launch(pilot, hud) - pilot.velocity;
    if (glm::length(shot - nose * guns_data::muzzle_mps) > .001f) return false;
    const glm::vec3 target{0, 250, -650}, walking{50, 0, 0};
    const auto cue = sim::fruit::lead(pilot, target, walking);
    return cue.x > 0 && cue.y > target.y && cue.z > target.z;
}
} // namespace

int main() {
    const bool small = drop(true), jumbo = drop(false), assist = aim();
    if (!assist) std::fprintf(stderr, "Incorrect inherited velocity, correction or aim cue\n");
    // Beyond the preview horizon, the HUD still copies the invalid marker.
    const float height = air_data::gravity_mps2 * orange::max_fall_s * orange::max_fall_s;
    const auto missed = sim::fruit::preview({0, height, 0}, glm::vec3(0.f), {});
    if (missed.valid || missed.seconds != 0 || missed.position != glm::vec3(0.f)) {
        std::fprintf(stderr, "Expired preview retained an impact marker\n");
        return 1;
    }
    return small && jumbo && assist ? 0 : 1;
}
