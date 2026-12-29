#pragma once
#include <engine/stage/stage.hpp>

namespace world {
struct WaterSurface {
    engine::stage::Object object;
    glm::vec3 anchor{};
    void load(engine::stage::Stage& stage);
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin, double seconds, unsigned quality);
};
} // namespace world
