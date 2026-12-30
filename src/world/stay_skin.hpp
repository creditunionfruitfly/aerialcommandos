#pragma once
#include "bridge_colors.hpp"
#include "materials.hpp"
#include "stay_fan.hpp"

namespace world::detail::stay {
namespace g=girder;
using tampa::fan::Edge;

inline void facet(Batch& batch,const Edge& a,const Edge& b,const Edge& c,const Edge& d) {
    const auto start=batch.next();
    const auto tangent=glm::normalize(b.at-a.at);
    const auto normal=glm::normalize(glm::cross(tangent,d.at-a.at));
    for (const auto& edge : {a,b,c,d}) {
        const auto shade=vec4(bridge_colors::yellow,edge.opacity);
        batch.mesh.vertices.push_back({edge.at,normal,edge.uv,{tangent,1},shade});
    }
    batch.face(start,start+1,start+2);
    batch.face(start,start+2,start+3);
}

// A single, linear alpha profile. Mips integrate both edges into a
// fractional pixel and then a continuous veil as the stays converge.
inline MeshBuilder::Maps coverage(MeshBuilder& builder) {
    using namespace engine::render;
    constexpr auto side=unsigned(g::coverage_px);
    static_assert(std::has_single_bit(side));
    Texture image{"Distant stays",side,side,std::bit_width(side),Format::srgb8,{}};
    image.bytes.reserve(side*side*6);
    for (unsigned y=0;y<side;++y)
        for (unsigned x=0;x<side;++x) {
            const auto alpha=tampa::fan::stripe((float(x)+.5f)/float(side));
            image.bytes.insert(image.bytes.end(),{255,255,255,channel(alpha)});
        }
    finishLevels(image);
    return {.albedo=builder.texture(std::move(image))};
}
} // namespace world::detail::stay
