#pragma once
#include "cover.hpp"
#include "ground_map.hpp"
#include "materials.hpp"
#include "tile_lod.hpp"

// District meshes and moving terrain share one projected surface. Keep its
// texture bit-identical so Stage can share the image across all three models.
namespace world::detail {
inline engine::render::Texture groundTexture(cover::field::Plan* plan) {
    constexpr unsigned side=cover::field::width;
    return {"Florida ground cover",side,side,std::bit_width(side),engine::render::Format::srgb8,
            cover::field::texture(plan)};
}

// This is the same three-map budget as the previous surface. Only the
// albedo needs individual roof and canopy marks at flight altitude.
inline MeshBuilder::Maps groundMaps(MeshBuilder& builder,cover::field::Plan* plan=nullptr) {
    using namespace engine::render;
    namespace lod = tile_lod;
    namespace d = ground_detail;
    constexpr unsigned width = cover::field::width;
    constexpr unsigned side = unsigned(lod::surface_pixels);
    constexpr unsigned step = width/side;
    static_assert(std::has_single_bit(side) && width%side==0);
    auto color=groundTexture(plan);
    Texture normal{"Canopy relief",side,side,std::bit_width(side),Format::rgba8,{}};
    Texture orm{"Soil texture",side,side,std::bit_width(side),Format::rgba8,{}};
    const auto sample=[&](unsigned x,unsigned z) {
        return float(color.bytes[4*((z%side)*step*width+(x%side)*step)+1])/255.f;
    };
    normal.bytes.reserve(side*side*6);
    orm.bytes.reserve(side*side*6);
    for (unsigned z=0;z<side;++z) {
        for (unsigned x=0;x<side;++x) {
            const auto u=(sample(x+side-1,z)-sample(x+1,z))*d::relief;
            const auto v=(sample(x,z+side-1)-sample(x,z+1))*d::relief;
            const auto n=glm::normalize(vec3(u,v,1))*.5f+.5f;
            normal.bytes.insert(normal.bytes.end(),{
                channel(n.x),channel(n.y),channel(n.z),255});
            const auto rough=d::roughness+(sample(x,z)-d::mean)*d::roughness_range;
            orm.bytes.insert(orm.bytes.end(),{255,channel(rough),0,255});
        }
    }
    return finishMaps(builder,color,normal,orm);
}

inline engine::render::Material groundMaterial(std::string name,float roughness) {
    namespace d = ground_detail;
    // The colour factors remain opaque. Only the vertices and the map use
    // their alpha for contrast. A zero cutoff keeps those surfaces solid.
    return {.name=std::move(name),.roughness=std::min(1.f,roughness/d::roughness),
            .normalScale=tile_lod::surface_relief,
            .shader=int(d::shader_index),.parameters={d::contrast,d::wet_taper_m,d::submerged,d::neutral}};
}
} // namespace world::detail
