#pragma once
#include "sim/combat.hpp"
#include <engine/stage/stage.hpp>
namespace host {struct World;}
#include <filesystem>
#include <memory>

namespace art {
// Render-only pool. A checkpoint resets visual debris without touching gameplay.
class Sortie {
    struct Scene;
    std::unique_ptr<Scene> scene;
  public:
    enum class TankerView { flight, boarding, hidden };
    Sortie();
    ~Sortie();
    void load(host::World& world,const std::filesystem::path& content={});
    void prepare(int mission);
    unsigned loaded() const;
    unsigned failed() const;
    void reset();
    void event(const sim::Event& cue, const sim::Encounter& fight, glm::vec3 origin);
    void place(const sim::Encounter& fight, const sim::State& jet, glm::vec3 origin, float lag, float dt, TankerView view);
    unsigned hulls() const;
    unsigned visibleTankers() const;
    unsigned projectiles() const;
};
} // namespace art
