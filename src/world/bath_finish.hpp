#pragma once
#include "bath_paint.hpp"
#include "materials.hpp"

namespace world::detail {
// A periodic grain for planed cedar and a second, isotropic finish for
// basalt. Relief and roughness follow the grooves of the albedo.
inline MeshBuilder::Maps bathFinish(MeshBuilder& builder, bool wood) {
    namespace p = bath_paint;
    using engine::render::Texture, engine::render::Format;
    const unsigned side = unsigned(p::map_px), levels = std::bit_width(side);
    Texture face{wood ? "Cut cedar" : "Basalt", side, side, levels, Format::srgb8, {}};
    Texture normal{wood ? "Wood grain" : "Fine chips", side, side, levels, Format::rgba8, {}};
    Texture mask{wood ? "Sealed wood" : "Stone pores", side, side, levels, Format::rgba8, {}};
    for (auto* t : {&face,&normal,&mask}) t->bytes.reserve(side*side*6);
    std::vector<float> profile(side*side);
    for (unsigned j = 0; j < side; ++j) {
        for (unsigned i = 0; i < side; ++i) {
            const vec2 uv = (vec2(i,j)+.5f)/float(side);
            const float grain = noise(int(i),int(j));
            float height = 0;
            if (wood) {
                const float wander = periodic(uv, int(p::grain_cells));
                const auto turnAt = uv.y*p::grain_stretch + p::grain_width*wander;
                height = p::grain_width*(std::sin(turn*turnAt) + grain);
            } else {
                height = p::stone_noise*grain;
                for (int k = 0; k < 3; ++k)
                    height += periodic(uv,int(p::stone_cells[k]))*p::stone_weights[k];
            }
            profile[j*side+i] = height;
            const auto tone = channel(std::sqrt(std::max(0.f,p::smooth_grain+height)));
            face.bytes.insert(face.bytes.end(),{tone,tone,tone,255});
            mask.bytes.insert(mask.bytes.end(),{tone,channel(p::smooth_grain-height),0,255});
        }
    }
    const auto f = [&](unsigned i, unsigned j) { return profile[(j%side)*side + i%side]; };
    for (unsigned j = 0; j < side; ++j) {
        for (unsigned i = 0; i < side; ++i) {
            const auto dx = f(i+side-1,j)-f(i+1,j), dy = f(i,j+side-1)-f(i,j+1);
            const vec3 n = glm::normalize(vec3(dx,dy,1.f/p::normal_gain))*.5f+.5f;
            normal.bytes.insert(normal.bytes.end(),{channel(n.x),channel(n.y),channel(n.z),255});
        }
    }
    return finishMaps(builder,face,normal,mask);
}
} // namespace world::detail
