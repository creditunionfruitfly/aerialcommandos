#pragma once
#include "combat.hpp"

namespace sim::fruit {
struct Landing {
    glm::vec3 position{0.f};
    float seconds{};
    bool valid{};
};

// The preview and dropped fruit share one drag equation. The optional
// small fruit is only a reference trajectory in the CPU tests.
void fall(glm::vec3& position, glm::vec3& velocity, glm::vec3 wind, float dt, bool small = false);
Landing preview(glm::vec3 position, glm::vec3 velocity, const Environment& world,
                const Terrain& terrain = {}, bool small = false);

// The cue marks where to point the nose, accounting for the moving jet,
// moving balloon and the carrot's arc. A carrot starts with jet velocity.
glm::vec3 lead(const State& player, glm::vec3 target, glm::vec3 motion);
glm::vec3 launch(const State& player, const Advisory& hud);
glm::vec3 bend(glm::vec3 from, glm::vec3 to, float radians);
float surface(glm::vec3 position, const Environment& world, const Terrain& terrain);
} // namespace sim::fruit
