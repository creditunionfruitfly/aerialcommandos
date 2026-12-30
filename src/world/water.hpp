#pragma once
#include <engine/stage/stage.hpp>
#include "impacts.hpp"

namespace engine::gpu {
class Pipeline;
struct Quality;
}

namespace world {
// Call for every pipeline construction after selecting screen reflections.
// The engine copies the planar rectangles and starts each host picture empty.
void prepareWater(engine::gpu::Quality& quality, glm::vec3 origin = glm::vec3(0.f));

class WaterSurface {
  public:
    void load(engine::stage::Stage& stage);
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin, double seconds, unsigned quality);
    void paint(engine::gpu::Pipeline& pipeline);
    unsigned peakRows() const { return peakRows_; }
    void reset(double seconds);
    void step(float elapsed);
    void impact(Splash hit) { events_.hit(hit); }
    void wake(glm::vec3 at, glm::vec3 velocity, float beam) { foam_.wake(at, velocity, beam); }
    std::span<const Splash> splashes() const { return events_.splashes(); }

  private:
    struct Plume {
        engine::stage::Object object;
        Splash hit;
        double birth{};
        float power{};
        bool visible{}, moved{};
    };
    engine::stage::Model model_;
    engine::stage::Object object_;
    glm::vec3 anchor_{0.f};
    glm::vec2 center_{0.f};
    glm::vec3 origin_{0.f};
    std::uint64_t painted_ = 0;
    unsigned peakRows_{};
    const engine::gpu::Pipeline* pipeline_{};
    sea::Impacts events_;
    sea::Foam foam_;
    std::vector<Plume> spray_;

    void showSpray(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin, double seconds);
};
} // namespace world
