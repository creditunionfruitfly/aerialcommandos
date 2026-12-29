#pragma once
#include "sea_field.hpp"
#include "sea_settings.hpp"
#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <span>
#include <stdexcept>

namespace world::sea {
struct SurfaceFrame {
    glm::vec2 center;
    glm::vec4 parameters;
};

// Mesh and wake texture follow the snapped center. Displacement falloff
// follows the continuous view focus. The shader gets four material floats
// shared by the current frame, motion vectors and the path tracer.
inline SurfaceFrame frame(glm::vec3 focus, double seconds, unsigned quality, bool wakes) {
    const glm::vec2 at(focus.x, focus.z);
    const float step = sea_settings::anchor_step_m;
    const auto center = glm::round(at / step) * step;
    const float high = glm::smoothstep(sea_field::level_m, sea_settings::displace_below_m, focus.y);
    const float profile = float(quality) + ((wakes ? .5f : 0.f) + .25f * high);
    // Half an offset stays at least a quarter step from every rounding
    // boundary. Use the final float flag (including any rounding up) so
    // seaAnchor also sees an exact anchor once the surface is flat.
    const bool flat = glm::fract(2.f * profile) >= .5f;
    const auto packed = flat ? center : center + (at - center) * .5f;
    return {center, {float(seconds), packed.x, packed.y, profile}};
}
// Eola shares a stage object with the district ground. An object-wide
// override would replace the land shader's contrast and tint with the
// lake coordinates. Only the still-water material gets these parameters.
template<class Material>
void lakeFrame(std::span<Material> materials, glm::vec2 pin, double seconds, unsigned quality) {
    for (auto& material : materials) {
        if (material.shader != int(sea_settings::shader_slot)) continue;
        material.parameters = glm::vec4(float(seconds), pin, float(quality) + .25f);
        return;
    }
    throw std::runtime_error("Missing lake water material");
}
} // namespace world::sea
