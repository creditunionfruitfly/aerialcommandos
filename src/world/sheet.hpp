#pragma once
#include "cladding.hpp"
#include "materials.hpp"

namespace world::detail {
// A pressed roof section. The two sloping flanks carry opposite tangent
// normals. Fastener rows, worn laps and zinc grain ride over the same folds.
inline MeshBuilder::Maps sheet(MeshBuilder& builder) {
    namespace c = cladding;
    using namespace engine::render;
    constexpr auto edge = unsigned(c::size_px);
    constexpr auto levels = std::bit_width(edge);
    Texture color{"Sheet metal", edge, edge, levels, Format::srgb8, {}};
    Texture normal{"Pressed ribs", edge, edge, levels, Format::rgba8, {}};
    Texture orm{"Seams and fasteners", edge, edge, levels, Format::rgba8, {}};
    for (auto* map : {&color, &normal, &orm}) map->bytes.reserve(edge*edge*6);
    for (unsigned j = 0; j < edge; ++j) {
        for (unsigned i = 0; i < edge; ++i) {
            const auto uv = (vec2(i,j)+.5f)/float(edge);
            const auto u = glm::fract(uv.x*c::ribs) - .5f;
            const auto v = glm::fract(uv.y*c::screw_pitch) - .5f;
            const auto d = std::abs(u);
            const bool slope = d > c::crest*.5f && d < c::crest*.5f + c::edge;
            const bool screw = glm::length(vec2(u,v*c::ribs/c::screw_pitch)) < c::screw_radius;
            const bool lap = std::abs(v) >= .5f - c::join_width;
            const auto haze = noise(int(i), int(j))*c::spangle + noise(int(i), 0)*c::streak;
            const float shade = (slope || lap ? c::fold_shade : 0.f) + (screw ? c::screw_tint : 0.f);
            const auto albedo = channel(std::sqrt(std::max(0.f, c::fresh+haze-shade)));
            const auto angle = slope ? glm::sign(u)*c::slope : 0.f;
            const auto n = glm::normalize(vec3(angle+haze, lap ? -c::slope : haze, 1))*.5f + .5f;
            color.bytes.insert(color.bytes.end(), {albedo,albedo,albedo,255});
            normal.bytes.insert(normal.bytes.end(), {channel(n.x),channel(n.y),channel(n.z),255});
            orm.bytes.insert(orm.bytes.end(), {channel(lap || slope ? c::occlusion : 1.f),
                             channel(c::matte+haze),channel(c::steel_gain-haze),255});
        }
    }
    return finishMaps(builder,color,normal,orm);
}
} // namespace world::detail
