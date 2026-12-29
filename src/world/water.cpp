#include "water.hpp"
#include "detail.hpp"
#include "coasts.hpp"
#include "spray_settings.hpp"
#include "foam_settings.hpp"
#include "regions.hpp"
#include <engine/device/pipeline.hpp>
#include <algorithm>
#include <array>
#include "sea_settings.hpp"
#include "sea_field.hpp"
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
                       .blend = true, .shader = int(w::shader_slot), .displacement = w::max_displacement_m,
                       .lobes = {.ior = sea::region::sea_medium_ior}});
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
    for (const auto& rect : foam_.draw(center_)) {
        const auto src = foam_.source(rect);
        (void)pipeline.paint(0, {rect.x, rect.y, rect.width, rect.height}, src.bytes, src.strideTexels);
        peakRows_ = std::max(peakRows_, rect.height);
    }
}

void WaterSurface::load(engine::stage::Stage& stage) {
    model_ = stage.load(ocean(), "Florida water");
    object_ = stage.spawn(model_);
    pipeline_ = nullptr;
    anchor_ = {};
    spray_.clear();
    const auto model = stage.load(detail::spray(), "Splash crown");
    for (unsigned i = 0; i < unsigned(spray_settings::capacity); ++i) {
        const auto object = stage.spawn(model);
        (void)stage.show(object, false);
        spray_.push_back({object, {}});
    }
    reset(0);
}

void WaterSurface::reset(double seconds) {
    peakRows_ = 0;
    events_.reset(seconds);
    foam_.clear();
    foam_.step(seconds);
    for (auto& plume : spray_) plume.power = 0;
}

void WaterSurface::step(float elapsed) {
    const auto splashes = events_.step(elapsed);
    const auto seconds = events_.seconds();
    foam_.step(seconds);
    for (const auto& hit : splashes) {
        foam_.impact(hit);
        if (spray_.empty()) continue;
        auto item = std::ranges::find_if(spray_, [](const auto& p) { return p.power == 0.f; });
        if (item == spray_.end()) {
            item = std::ranges::min_element(spray_, {}, [](const auto& p) {
                return p.birth + (p.hit.orange ? spray_settings::life_s : 0.f);
            });
            if (item->hit.orange && !hit.orange) continue;
        }
        item->hit = hit;
        item->birth = seconds;
        const auto impulse = std::clamp(std::sqrt(hit.speed / foam_settings::speed_mps),
                                        foam_settings::impulse_min, 1.f);
        item->power = impulse * (hit.orange ? 1.f : spray_settings::small);
        item->moved = true;
    }
}

void WaterSurface::showSpray(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin, double seconds) {
    for (auto& item : spray_) {
        const auto age = float(std::max(0., seconds - item.birth));
        if (age >= item.power * spray_settings::life_s) item.power = 0;
        const bool present = item.power > 0 && glm::distance(position, item.hit.at) <= spray_settings::distance_m;
        if (item.visible != present) {
            (void)stage.show(item.object, present);
            item.visible = present;
            item.moved = true;
        }
        if (!present) continue;
        const auto relative = item.hit.at - origin;
        if (item.moved || origin != origin_) {
            (void)stage.move(item.object, glm::translate(glm::mat4(1), relative), engine::stage::Motion::teleport);
            item.moved = false;
        }
        (void)stage.parameters(item.object, glm::vec4(age, item.power, relative.y, item.hit.orange ? -2.f : -1.f));
    }
}

void WaterSurface::place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin,
                         double seconds, unsigned quality) {
    events_.origin(origin);
    showSpray(stage, position, origin, seconds);
    origin_ = origin;
    auto midpoint = glm::round(position / w::anchor_step_m) * w::anchor_step_m;
    midpoint.y = 0;
    center_ = detail::xz(midpoint);
    if (midpoint - origin != anchor_) {
        anchor_ = midpoint - origin;
        (void)stage.move(object_, glm::translate(glm::mat4(1), anchor_), engine::stage::Motion::teleport);
    }
    // Indirect and stock tracing paths that read material factors get the
    // same regional hue even if they do not evaluate the custom shader.
    auto& material = stage.materials(model_).front();
    material.base = glm::vec4(sea::palette({position.x, position.z}).water.deep, 1);
    // Surface coordinates and wave phases stay in the world grid on a rebase.
    // The preset fraction carries a wake flag and a smooth high-eye fade.
    // This skips quiet-sea wake reads and subpixel vertex work at altitude.
    const float high = glm::smoothstep(sea_field::level_m, w::displace_below_m, position.y);
    const float flags = (foam_.active() ? .5f : 0.f) + .25f * high;
    (void)stage.parameters(object_, glm::vec4(float(seconds), midpoint.x, midpoint.z, float(quality) + flags));
}
} // namespace world
