#include "detail.hpp"
#include "spray_settings.hpp"
#include "sea_settings.hpp"

namespace world::detail {
namespace {
namespace cfg = spray_settings;

// UV stores radial and vertical launch velocity in metres per second. Vertex
// RG holds the azimuth. Adjacent rim segments have different launch angles.
void rim(Batch& jets, Random& rng) {
    const auto n = unsigned(cfg::spokes);
    for (unsigned i = 0; i < n; ++i) {
        const auto axis = circle(turn * float(i) / float(n));
        const auto azimuth = axis * .5f + .5f;
        const auto lift = rng.range(cfg::lower, cfg::max_fraction) * cfg::rim_lift_mps;
        const auto speed = rng.range(cfg::lower, cfg::max_fraction) * cfg::rim_flare_mps;
        const auto tangent = vec4(-axis.y, 0, axis.x, 1);
        const auto normal = glm::normalize(horizontal(axis, cfg::lower));
        const auto base = horizontal(axis * cfg::sheet_base_m, cfg::sheet_foot_m);
        const auto top = horizontal(axis * cfg::sheet_top_m);
        jets.mesh.vertices.push_back({base, normal, {speed * cfg::lower, 0}, tangent, {azimuth, 0, 1}});
        jets.mesh.vertices.push_back({top, normal, {speed, lift}, tangent, {azimuth, 1, 1}});
        const auto a = i * 2, b = ((i+1) % n) * 2;
        jets.face(a, a+1, b);
        jets.face(a+1, b+1, b);
    }
}

void droplets(Batch& jets, Random& rng) {
    for (int k = 0; k < int(cfg::drops); ++k) {
        const auto axis = circle(rng.unit() * turn);
        const auto azimuth = axis * .5f + .5f;
        const auto radius = rng.range(cfg::min_fraction, cfg::max_fraction) * cfg::jet_radius_m;
        const auto center = horizontal(axis * rng.range(cfg::sheet_base_m, cfg::sheet_top_m));
        const vec2 launch{rng.range(cfg::min_fraction, cfg::max_fraction) * cfg::rim_flare_mps,
                          rng.range(cfg::lower, cfg::max_fraction) * cfg::jet_mps};
        const auto length = glm::normalize(horizontal(axis * launch.x, launch.y));
        const auto across = vec3(-axis.y, 0, axis.x);
        const auto around = glm::cross(length, across);
        const auto base = jets.next();
        const auto tone = rng.unit();
        for (const auto n : {length, -length, across, around, -across, -around}) {
            const auto tangent = std::abs(glm::dot(n, length)) > cfg::lower ? across : length;
            const auto r = radius * (tangent == across ? cfg::drop_axis : 1.f);
            jets.mesh.vertices.push_back({center + r * n, n, launch, {tangent, 1}, {azimuth, tone, 1}});
        }
        for (unsigned i = 0; i < 4; ++i) {
            const auto a = base + 2 + i, b = base + 2 + (i+1) % 4;
            jets.face(base, a, b);
            jets.face(base+1, b, a);
        }
    }
}
} // namespace

Scene spray() {
    Batch jets;
    Random rng{std::uint32_t(cfg::seed)};
    rim(jets, rng);
    droplets(jets, rng);
    MeshBuilder builder;
    jets.submit(builder, {.name="Spray", .base={cfg::white, 1}, .roughness=cfg::roughness,
                          .cutoff=.5f, .doubleSided=true, .shader=int(sea_settings::shader_slot),
                          .parameters={0, 1, 0, -1}, .displacement=cfg::max_displacement_m});
    return builder.finish();
}
} // namespace world::detail
