#pragma once
#include "materials.hpp"

namespace world::detail {
struct Texel {
    vec3 color;
    float relief;
    float ambient;
    float roughness;
    float metallic = 0;
};

// A periodic height field gives matching slopes on the last and first
// texels. Shade, normals and the packed material all use the same pattern.
inline MeshBuilder::Maps grain(MeshBuilder& builder, const char* name, unsigned edge, float depth, auto sample) {
    using namespace engine::render;
    const unsigned levels = std::bit_width(edge);
    Texture color{name,edge,edge,levels,Format::srgb8,{}};
    Texture normal{std::string(name)+" relief",edge,edge,levels,Format::rgba8,{}};
    Texture orm{std::string(name)+" finish",edge,edge,levels,Format::rgba8,{}};
    for (auto* map : {&color,&normal,&orm}) map->bytes.reserve(edge*edge*6);
    std::vector<float> heights(edge*edge);
    for (unsigned y=0; y<edge; ++y) {
        for (unsigned x=0; x<edge; ++x) {
            const auto t = sample((vec2(x,y)+.5f)/float(edge),noise(int(x),int(y)));
            const auto rgb = glm::sqrt(glm::clamp(t.color,vec3(0),vec3(1)));
            color.bytes.insert(color.bytes.end(),{channel(rgb.r),channel(rgb.g),channel(rgb.b),255});
            orm.bytes.insert(orm.bytes.end(),{channel(t.ambient),channel(t.roughness),channel(t.metallic),255});
            heights[y*edge+x] = t.relief;
        }
    }
    const auto h = [&](unsigned x, unsigned y) { return heights[(y%edge)*edge+(x%edge)]; };
    for (unsigned y=0; y<edge; ++y) {
        for (unsigned x=0; x<edge; ++x) {
            const float u = h(x+edge-1,y)-h(x+1,y), v = h(x,y+edge-1)-h(x,y+1);
            const auto n = .5f+.5f*glm::normalize(vec3(depth*u,depth*v,1));
            normal.bytes.insert(normal.bytes.end(),{channel(n.x),channel(n.y),channel(n.z),255});
        }
    }
    return finishMaps(builder,color,normal,orm);
}
} // namespace world::detail
