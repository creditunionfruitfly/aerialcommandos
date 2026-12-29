#include "water.hpp"
#include "detail.hpp"
#include "sea_settings.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace world {
namespace {
namespace w = sea_settings;

// One continuous polar grid with a dense, nearly uniform center. The camera
// always stays inside that center. Far vertices rapidly open out to the horizon.
engine::render::Scene ocean() {
    detail::Batch surface;
    constexpr auto spokes = unsigned(w::segments), rings = unsigned(w::rings);
    const auto vertex = [&](glm::vec2 xz) {
        surface.mesh.vertices.push_back({detail::horizontal(xz), detail::up, xz, {1, 0, 0, -1}, {1, 1, 1, 1}});
    };
    vertex({});
    for (unsigned j = 1; j <= rings; ++j) {
        const float q = std::max(0.f, (float(j)-w::inner_rings) / (w::rings - w::inner_rings));
        const float t = q * q * q;
        const float radius = float(j) * w::near_m + (w::horizon_m - w::rings * w::near_m) * t * t;
        const auto first = surface.next();
        for (unsigned i = 0; i < spokes; ++i) {
            vertex(detail::circle(detail::turn * float(i) / w::segments) * radius);
            const auto a = first + i, b = first + (i + 1) % spokes;
            if (first == 1) surface.face(0, b, a);
            else {
                surface.face(a - spokes, b - spokes, a);
                surface.face(a, b - spokes, b);
            }
        }
    }
    detail::MeshBuilder b;
    surface.submit(b, {.name = "Florida water", .base = {w::deep, 1}, .roughness = w::roughness,
                       .blend = true, .shader = int(w::shader_slot), .displacement = w::max_displacement_m});
    return b.finish();
}
} // namespace

void WaterSurface::load(engine::stage::Stage& stage) {
    object = stage.spawn(stage.load(ocean(), "Lake and Gulf"));
    anchor = {};
}

void WaterSurface::place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin,
                         double seconds, unsigned quality) {
    auto midpoint = glm::round(position / w::anchor_step_m) * w::anchor_step_m;
    midpoint.y = 0;
    if (midpoint - origin != anchor) {
        anchor = midpoint - origin;
        (void)stage.move(object, glm::translate(glm::mat4(1), anchor), engine::stage::Motion::teleport);
    }
    // Surface coordinates and wave phases stay in the world grid on a rebase.
    (void)stage.parameters(object, glm::vec4(float(seconds), midpoint.x, midpoint.z, float(quality)));
}
} // namespace world
