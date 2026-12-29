#pragma once
#include <cstdint>
#include <span>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace world::sea {
// Horizontal input in absolute east/south metres. Time is the match clock.
// displacement() accepts the undeformed grid point. height() accepts the
// actual position of a floating body, after the horizontal Gerstner offset.
glm::vec3 displacement(glm::vec2 rest, double seconds);
float height(glm::vec2 at, double seconds);

struct Medium {
    glm::vec3 deep, shelf, absorption, reflection;
};
struct Palette {
    glm::vec2 northWest; // degrees north and degrees west
    float coast, brown, still;
    Medium water;
};
std::span<const std::uint8_t> coastMask();
Palette palette(glm::vec2 at);
} // namespace world::sea
