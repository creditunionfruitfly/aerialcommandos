#pragma once

#include "foam.hpp"
#include <memory>

namespace world::sea {
// An isolated physics scene: no state or contact is sent back to flight.
// Clock is the host's match time, including the elapsed part of a restored save.
class Impacts {
  public:
    Impacts();
    ~Impacts();
    void reset(double clock = 0);
    void origin(glm::vec3 absolute);
    void hit(Splash hit);
    std::span<const Splash> step(float elapsed);
    std::span<const Splash> splashes() const { return splashes_; }
    double seconds() const { return seconds_; }

  private:
    struct Pool;
    std::unique_ptr<Pool> pool_;
    std::vector<Splash> splashes_;
    glm::vec3 origin_{0.f};
    double seconds_{};
};
} // namespace world::sea
