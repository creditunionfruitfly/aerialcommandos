#include "water.hpp"
#include "detail.hpp"
#include "coasts.hpp"
#include "regions.hpp"
#include <engine/device/pipeline.hpp>
#include <array>
#include "sea_settings.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace world {
namespace {
namespace w = sea_settings;
thread_local std::uint64_t generation = 0;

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

void prepareWater(engine::gpu::Quality& quality, glm::vec3 origin) {
    using namespace engine::gpu;
    quality.hostPictures = {{.width=unsigned(coasts::wake_pixels), .height=unsigned(coasts::wake_pixels)},
                            {.width=unsigned(coasts::raster_size), .height=unsigned(coasts::raster_size),
                             .format=Picture::r8}};
    if (quality.screenReflections) {
        // The list is borrowed during construction and copied into the pipeline.
        static thread_local std::array<ReflectionPlane, 2> planes;
        const auto lake = sea::region::sea_eola;
        planes[0] = {.center=coasts::spring - origin, .halfExtent=glm::vec2(coasts::spring_m),
                     .maxRoughness=coasts::river_roughness};
        planes[1] = {.center=glm::vec3(lake.x, 0, lake.y) - origin, .halfExtent=glm::vec2(coasts::lake_eola_m),
                     .maxRoughness=coasts::river_roughness};
        quality.reflectionPlanes = planes;
    } else {
        quality.reflectionPlanes = {};
    }
    ++generation;
}

void WaterSurface::paint(engine::gpu::Pipeline& pipeline) {
    if (pipeline_ != &pipeline || painted_ != generation) {
        const auto n = unsigned(coasts::raster_size);
        (void)pipeline.paint(1, {0, 0, n, n}, sea::coastMask());
        pipeline_ = &pipeline;
        painted_ = generation;
    }
}

void WaterSurface::load(engine::stage::Stage& stage) {
    model = stage.load(ocean(), "Florida water");
    object = stage.spawn(model);
    pipeline_ = nullptr;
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
    // Indirect and stock tracing paths that read material factors get the
    // same regional hue even if they do not evaluate the custom shader.
    auto& material = stage.materials(model).front();
    material.base = glm::vec4(sea::palette({position.x, position.z}).water.deep, 1);
    // Surface coordinates and wave phases stay in the world grid on a rebase.
    (void)stage.parameters(object, glm::vec4(float(seconds), midpoint.x, midpoint.z, float(quality)));
}
} // namespace world
