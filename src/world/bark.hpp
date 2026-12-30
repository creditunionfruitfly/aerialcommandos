#pragma once
#include "grain.hpp"
#include "wood_detail.hpp"

namespace world::detail::bark {
namespace w = wood_detail;

// Palm scars wrap the trunk. The hardwood fissures run up the bole and
// split into shorter plates as the low-frequency grain changes direction.
inline MeshBuilder::Maps trunk(MeshBuilder& builder, bool palm) {
    const auto surface = [palm](vec2 p, float fleck) {
        const auto uv = palm ? vec2(p.y,p.x) : p;
        const float warp = periodic(uv,int(w::bark_cells));
        const float grain = periodic(uv,int(w::bark_veins));
        const float phase = uv.x*w::bark_veins + w::scar_warp*warp;
        const float seam = std::abs(glm::fract(phase)-.5f);
        const float split = 1-glm::smoothstep(0.f,w::scar_width,seam);
        const float crack = palm ? split : std::max(split,glm::max(0.f,grain-warp));
        const float shade = w::bark_shade + (fleck+grain)*w::bark_grain - w::scar_dark*crack;
        const auto rgb = vec3(shade, shade+w::bark_grain*warp, shade-w::bark_grain*grain);
        return Texel{rgb, shade, std::lerp(1.f,w::surface_occlusion,crack), w::bark_roughness};
    };
    return grain(builder,palm ? "Palm scars" : "Split bark",unsigned(w::pixels),w::bark_relief,surface);
}

inline MeshBuilder::Maps crown(MeshBuilder& builder) {
    return grain(builder,"Broadleaf clusters",unsigned(w::pixels),w::vein_relief,[](vec2 uv, float fleck) {
        const float tuft = periodic(uv,int(w::canopy_cells));
        const float sprig = periodic(uv,int(w::canopy_flakes));
        const float value = w::canopy_depth*tuft + w::canopy_grain*(sprig+fleck);
        const auto rgb = vec3(w::canopy_shade + value) + w::bark_grain*vec3(tuft,sprig,-tuft);
        return Texel{rgb, value, std::lerp(w::surface_occlusion,1.f,.5f+tuft), w::canopy_roughness};
    });
}
} // namespace world::detail::bark
