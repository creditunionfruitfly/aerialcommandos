#pragma once
#include <engine/stage/stage.hpp>
#include <vector>

namespace world {
class Steam {
  public:
    void load(engine::stage::Stage&);
    void place(engine::stage::Stage&, glm::vec3 position, glm::vec3 origin, double seconds);

  private:
    struct Plume { engine::stage::Object object; float phase = 0; };
    std::vector<Plume> plumes_;
    glm::vec3 origin_{0.f};
    bool visible_ = false;
};
} // namespace world
