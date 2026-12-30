#pragma once
#include "alloy.hpp"
#include "grain.hpp"

namespace world::detail {
// Paired folds, returns and round rivet heads catch light from either side.
// Keep the chips in the finish subtle to avoid a grid of glints in flight.
inline MeshBuilder::Maps rolled(MeshBuilder& mesh) {
    namespace m = alloy;
    return grain(mesh,"Rolled panels",unsigned(m::pixels),m::relief,[](vec2 uv,float salt) {
        const auto tile=vec2(m::columns,m::rows)*uv;
        const auto offset=glm::abs(glm::fract(tile)-.5f);
        const auto p=.5f-offset;
        const auto seam=std::min(p.x,p.y);
        const auto crack=1-glm::smoothstep(0.f,m::join,seam);
        const auto ridge=1-glm::smoothstep(m::join,m::crimp,seam);
        const auto rivet=1-glm::smoothstep(0.f,m::stud,glm::length(p-m::inset));
        const auto plate=glm::floor(tile);
        const auto mottling=periodic(uv,int(m::clouds))*m::cloud_gain + salt*m::scuff_gain;
        const auto value=m::reflectance+mottling+m::rib_gain*noise(int(plate.x),int(plate.y));
        const auto crimp=ridge+rivet;
        const auto level = value+m::rib_light*crimp;
        return Texel{vec3(std::lerp(level,m::joint_shade,crack)),mottling+crimp-crack,
                     std::lerp(1.f,m::joint_ao,crack),m::roughness-mottling,1.f-crack};
    });
}
} // namespace world::detail
