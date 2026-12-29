#include "tangent.hpp"
#include "loofah.hpp"
#include <engine/render/primitives.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <numbers>

namespace art {
using namespace ::engine::render;
using namespace loofah;
using glm::mat4, glm::vec3;

Scene tangent() {
    MeshBuilder builder;
    const auto paint = builder.material({.name = "Shell", .base = {shell, 1}, .roughness = paint_roughness});
    const auto panel = builder.material({.name = "Wings", .base = {wing, 1}, .roughness = paint_roughness});
    const auto metal = builder.material({.name = "Pods", .base = {pod_color, 1}, .roughness = metal_roughness});
    const auto dark = builder.material({.name = "Outlets", .base = {exhaust, 1}});
    const auto core = builder.material({.name = "Hot core", .base = {exhaust, 1}, .emissive = engine_glow});
    const auto rounded = builder.geometry(sphere());
    builder.mesh(rounded, paint, glm::scale(glm::translate(mat4(1), body_center), body_radius));

    for (float side : {-1.f, 1.f}) {
        const auto at = [side](vec3 p) { return glm::translate(mat4(1), p * vec3(side, 1, 1)); };
        // Sweep the chord of a box and narrow it at the tip. Keep outward winding on both sides.
        const auto foil = [&](vec3 origin, float span, float root, float tip, float sweepDistance, float cant) {
            auto shape = box(span, wing_thickness, 1);
            for (auto& vertex : shape.vertices) {
                const float x = side * vertex.position.x / span;
                vertex.position.z = x * sweepDistance + vertex.position.z * std::lerp(root, tip, x + .5f);
            }
            recomputeFrames(shape);
            builder.mesh(std::move(shape), panel, glm::rotate(at(origin), side * glm::radians(cant), vec3(0, 0, 1)));
        };
        foil(wing_offset, wing_span, root_chord, tip_chord, sweep, 0);
        foil(tail_offset, tail_span, tail_chord, tail_chord * tip_ratio, tail_sweep, tail_cant_deg);
        foil(fin_offset, fin_span, fin_chord, fin_chord * tip_ratio, tail_sweep, 0);
        builder.mesh(rounded, metal, glm::scale(at(pod_offset), pod_radius));
        const auto outlet = glm::rotate(at(outlet_offset), std::numbers::pi_v<float> / 2, vec3(1, 0, 0));
        builder.mesh(cylinder(outlet_radius, outlet_radius, outlet_length), paint, outlet);
        builder.mesh(cylinder(pipe_radius, pipe_radius, pipe_length), dark, outlet);
        builder.mesh(cylinder(core_radius, core_radius, core_length), core, outlet);
    }
    return builder.finish();
}

Scene sea() {
    MeshBuilder builder;
    const auto blue = builder.material({.name = "Sea", .base = {water, 1}, .roughness = water_roughness});
    builder.mesh(plane(sea_width, sea_width), blue, glm::rotate(mat4(1), -std::numbers::pi_v<float> / 2, vec3(1, 0, 0)));
    return builder.finish();
}
} // namespace art
