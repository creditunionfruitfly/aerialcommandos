#pragma once

#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <span>
#include <string_view>
#include <vector>

namespace world {
// EPSG:3086, metres. Keep northing positive in storage and reverse it only at the scene boundary.
struct Projected {
    double east{}, north{};
};
struct Anchor {
    std::string_view id, name, theater;
    Projected point;
    double latitude{}, longitude{};
};
struct Place {
    std::string_view id, name;
    glm::vec3 position; // east, up, south from Fort Loofah
    std::string_view theater;
};
std::span<const Anchor> theaters();
std::span<const Anchor> points();
Projected fort();
glm::dvec3 local(Projected point, Projected origin, double altitude = 0);
Projected projected(glm::dvec3 position, Projected origin);
std::span<const Place> places();

// Top left is (0,0), north is up. Values beyond the chart continue linearly.
glm::vec2 mapUV(glm::vec3 position);
glm::vec3 fromMap(glm::vec2 uv);
std::vector<std::uint8_t> chart(); // 1024 x 1024 RGBA8 (sRGB)

bool onRunway(float east, float south);
float height(float east, float south);

namespace loofah {
// Elliptical coordinates shared by the collision profile and the shoreline mesh.
glm::vec2 shore(float radians);
float elevation(float radius);
float radius(float east, float south);
} // namespace loofah
} // namespace world
