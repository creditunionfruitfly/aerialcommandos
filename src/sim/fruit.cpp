#include "fruit.hpp"
#include "air_data.hpp"
#include "guns_data.hpp"
#include "orange_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::fruit {
namespace {
namespace orange = orange_data;
constexpr float rad = std::numbers::pi_v<float> / 180;
constexpr glm::vec3 gravity{0, -air_data::gravity_mps2, 0};
constexpr float seaDensity = air_data::pressure_Pa /
                             (air_data::temperature_K * air_data::gas_constant_J_per_kgK);

constexpr float resistance(bool small) {
    const float diameter = small ? orange::small_diameter_m : orange::diameter_m;
    const float mass = small ? orange::small_mass_kg : orange::mass_kg;
    const float area = std::numbers::pi_v<float> * diameter * diameter / 4;
    return .5f * seaDensity * orange::drag * area / mass;
}

glm::vec3 acceleration(glm::vec3 relative, float k) {
    return gravity - relative * (k * glm::length(relative));
}
} // namespace

float surface(glm::vec3 position, const Environment& world, const Terrain& terrain) {
    const auto absolute = position + (runway::center - world.runwayCenter);
    if (terrain.height) return terrain.height(absolute.x, absolute.z);
    return world.ground;
}

void fall(glm::vec3& position, glm::vec3& velocity, glm::vec3 wind, float dt, bool small) {
    const float k = resistance(small);
    const glm::vec3 mid = velocity + acceleration(velocity - wind, k) * (.5f * dt);
    position += mid * dt;
    velocity += acceleration(mid - wind, k) * dt;
}

Landing preview(glm::vec3 position, glm::vec3 velocity, const Environment& world,
                const Terrain& terrain, bool small) {
    // The tiny comparison fruit sheds speed quickly. Use finer time steps
    // for that path, and interpolate the exact surface crossing in both.
    const float dt = small ? tick : tick * orange::preview_stride;
    float above = position.y - surface(position, world, terrain);
    if (above <= 0) return {position, 0, true};
    const int steps = static_cast<int>(orange::max_fall_s / dt);
    for (int i = 0; i < steps; ++i) {
        const auto previous = position;
        fall(position, velocity, world.wind, dt, small);
        const float height = position.y - surface(position, world, terrain);
        if (height <= 0) {
            const float fraction = above / (above - height);
            return {glm::mix(previous, position, fraction), (static_cast<float>(i) + fraction) * dt, true};
        }
        above = height;
    }
    return {};
}

glm::vec3 bend(glm::vec3 from, glm::vec3 to, float radians) {
    const auto length = glm::length(to);
    if (length == 0) return from;
    const glm::vec3 desired = to / length;
    const float dot = std::clamp(glm::dot(from, desired), -1.f, 1.f);
    if (dot >= std::cos(radians)) return desired;
    const auto tangent = desired - from * dot;
    if (glm::length(tangent) == 0) return from;
    return from * std::cos(radians) + glm::normalize(tangent) * std::sin(radians);
}

glm::vec3 lead(const State& player, glm::vec3 target, glm::vec3 motion) {
    const auto delta = target - player.position;
    const auto drift = motion - player.velocity;
    float time = glm::length(delta) / guns_data::muzzle_mps;
    glm::vec3 aim = target;
    for (int i = 0; i < 8; ++i) {
        time = std::min(time, guns_data::lifetime_s);
        aim = target + drift * time - gravity * (.5f * time * time);
        time = glm::length(aim - player.position) / guns_data::muzzle_mps;
    }
    return aim;
}

glm::vec3 launch(const State& player, const Advisory& hud) {
    const auto nose = forward(player.heading, player.pitch);
    const auto direction = player.mode == Mode::easy && hud.hasLead ?
        bend(nose, hud.lead - player.position, guns_data::assist_deg * rad) : nose;
    return player.velocity + direction * guns_data::muzzle_mps;
}
} // namespace sim::fruit
