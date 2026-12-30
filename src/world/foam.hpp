#pragma once

#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <span>
#include <vector>

namespace world {
struct Splash {
    glm::vec3 at{0.f};
    float speed = 0;
    bool orange = false;
};

namespace sea {
// RGBA8 is broken bow waves, white spray, orange pulp and a ripple height.
// All events use absolute metres. Only the upload window follows the camera.
class Foam {
  public:
    struct Update {
        unsigned x, y, width, height;
    };
    struct Source {
        std::span<const std::uint8_t> bytes;
        unsigned strideTexels;
    };
    Source source(Update rect) const;
    void step(double clock);
    void clear();
    void impact(Splash hit);
    void wake(glm::vec3 at, glm::vec3 velocity, float beam);
    std::span<const Update> draw(glm::vec2 center);
    std::span<const std::uint8_t> pixels() const { return pixels_; }
    std::size_t active() const { return hits_.size() + trails_.size(); }

  private:
    struct Hit {
        Splash splash;
        double birth;
    };
    struct Trail {
        glm::vec2 at, direction;
        float speed, beam;
        double birth;
    };
    double clock_{};
    std::vector<Hit> hits_;
    std::vector<Trail> trails_;
    std::vector<std::uint8_t> pixels_;
    std::vector<Update> changes_;
    std::vector<std::uint8_t> touched_;
    glm::vec2 center_{0.f};

    void stamp(glm::vec2 p, float radius, float crest, glm::vec3 tint);
    void disturbance(const Hit& hit);
    void stream(const Trail& trail);
};
} // namespace sea
} // namespace world
