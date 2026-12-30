#pragma once
#include "materials.hpp"
#include "street_paint.hpp"

namespace world::detail::street {
namespace k = street_paint;
inline MeshBuilder::Maps lanes(MeshBuilder& b,bool divided) {
    using namespace engine::render;
    constexpr auto side=unsigned(k::pixels);
    Texture color{divided?"Divided road":"Local streets",side,side,std::bit_width(side),Format::srgb8,{}};
    color.bytes.reserve(side*side*6);
    for (unsigned j=0;j<side;++j) {
        for (unsigned i=0;i<side;++i) {
            const auto st=(vec2(i,j)+.5f)/float(side);
            const auto across=std::abs(st.x-.5f);
            vec3 rgb=divided?k::motorway:k::road;
            if (across>k::road_width) rgb=k::sidewalk;
            else if (across>k::road_width-k::marking) rgb=k::white;
            else if (divided && across<k::median) rgb=k::paint;
            else if (glm::fract(st.y*k::dashes)>k::break_fraction) {
                if (divided) {
                    const auto stripe=std::abs(std::remainder(across,k::road_width/k::lanes));
                    if (stripe<k::marking*.5f) rgb=k::white;
                } else if (across<k::marking) rgb=k::sand;
            }
            rgb=glm::sqrt(rgb*(1+noise(int(i),int(j))*k::grain));
            color.bytes.insert(color.bytes.end(),{channel(rgb.x),channel(rgb.y),channel(rgb.z),255});
        }
    }
    finishLevels(color);
    return {.albedo=b.texture(std::move(color))};
}

} // namespace world::detail::street
