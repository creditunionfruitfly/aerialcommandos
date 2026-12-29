#pragma once
#include "sim/combat.hpp"
#include <engine/stage/stage.hpp>
#include <filesystem>
#include <memory>

namespace art {
// Render-only pool. A checkpoint resets visual debris without touching gameplay.
class Sortie {
    struct Scene;
    std::unique_ptr<Scene> scene;
  public:
    Sortie();
    ~Sortie();
    void load(engine::stage::Stage& stage, const std::filesystem::path& content);
    void reset();
    void event(const sim::Event& cue, const sim::Encounter& fight, glm::vec3 origin);
    void place(const sim::Encounter& fight, const sim::State& jet, glm::vec3 origin, float lag, float dt);
    unsigned hulls() const;
    unsigned projectiles() const;
};
} // namespace art
