#pragma once
#include <engine/stage/stage.hpp>
#include <cstdint>

namespace engine::gpu {
class Pipeline;
struct Quality;
}

namespace world {
// Call for every pipeline construction after selecting screen reflections.
// The engine copies the planar rectangles and starts each host picture empty.
void prepareWater(engine::gpu::Quality& quality, glm::vec3 origin = {});

struct WaterSurface {
    engine::stage::Model model;
    engine::stage::Object object;
    glm::vec3 anchor{};
    void load(engine::stage::Stage& stage);
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin, double seconds, unsigned quality);
    void paint(engine::gpu::Pipeline& pipeline);

  private:
    std::uint64_t painted_ = 0;
    const engine::gpu::Pipeline* pipeline_{};
};
} // namespace world
