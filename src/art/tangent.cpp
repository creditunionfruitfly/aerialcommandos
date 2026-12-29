#include "tangent.hpp"
#include "loofah.hpp"
#include <engine/render/primitives.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <numbers>

namespace art {
using namespace ::engine::render;
using namespace loofah;
using glm::mat4, glm::vec3;

Scene sea() {
    MeshBuilder builder;
    const auto blue = builder.material({.name = "Sea", .base = {water, 1}, .roughness = water_roughness});
    builder.mesh(plane(sea_width, sea_width), blue, glm::rotate(mat4(1), -std::numbers::pi_v<float> / 2, vec3(1, 0, 0)));
    return builder.finish();
}
} // namespace art
