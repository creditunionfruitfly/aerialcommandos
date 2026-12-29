#pragma once
#include <engine/stage/stage.hpp>
#include <glm/vec3.hpp>
#include "landscape.hpp"

namespace world {
// The simulation speaks absolute Fort Loofah coordinates. The stage gets only
// origin-relative transforms, including after a spectator jump.
class Florida {
  public:
    void load(engine::stage::Stage& stage, const std::filesystem::path& content = "content");
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin = {});

  private:
    TerrainSurface ground_;
    engine::stage::Object island_, buildings_, vegetation_;
    glm::vec3 origin_{};
    bool baseVisible_ = true, nearVisible_ = true;
};
} // namespace world
