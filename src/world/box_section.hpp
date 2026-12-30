#pragma once
#include "crossing.hpp"
#include "bridge_details.hpp"
#include "girder.hpp"

namespace world::tampa::soffit {
namespace g = girder;
namespace d = bridge_details;
namespace b = bridge_layout;
constexpr float shoulder=halfSpan+b::stay_span_m+b::high_bays*b::high_step_m+b::mid_bays*b::mid_step_m;
constexpr auto width=b::width_m*.5f;
constexpr unsigned half=11, outerToe=7, innerToe=8;
using Outline=std::array<vec2,half*2>;

// Cross the section from the northeast lip through the belly and back.
// The lower span opens into paired boxes over the two rows of piers.
// The inboard stations remain on the same flat plane in the high spans.
inline Outline section(float station) {
    const float split=glm::smoothstep(shoulder,shoulder+b::low_step_m,std::abs(station));
    const float depth=deckDepth(station), skin=b::skin_m;
    const auto x=glm::mix(g::high_outer_m,g::low_outer_m,split);
    const float outer=std::lerp(b::box_m*.5f,d::lower_offset_m+d::lower_span_m*.5f,split);
    const float inner=std::lerp(g::high_center_m,d::lower_offset_m-d::lower_span_m*.5f,split);
    Outline rim{{
        {width,0}, {width,-g::lip_m}, {x.x,-skin*g::first_drop}, {x.y,-skin},
        {x.z,-std::lerp(skin,depth,g::shoulder)},
        {std::lerp(g::high_web_m,g::low_web_m,split),-std::lerp(skin,depth,g::slope)},
        {outer+g::bevel_m,-depth+g::bevel_m}, {outer,-depth},
        {inner,-depth}, {inner-g::bevel_m,-depth+g::bevel_m*split},
        {std::lerp(g::high_step_m,g::low_step_m,split),-std::lerp(depth,skin,split)}
    }};
    for (unsigned i=0;i<half;++i) rim[rim.size()-1-i]={-rim[i].x,rim[i].y};
    return rim;
}
} // namespace world::tampa::soffit
