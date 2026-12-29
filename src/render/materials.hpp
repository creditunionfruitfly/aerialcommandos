#pragma once

namespace raster {
// The cast, landscape, sea and spray keep their shader, sides and blending
// after setup. Hidden cast members already own their draws. Only flying
// fruit can add draws later, and only steam and confetti change opacity.
// They all use the stock two-sided material. Keep the ordinary compiler
// queue if either variant is missing from the startup scene.
inline bool fixedMaterials(const auto& scene) {
    bool solid=false, blended=false;
    for(const auto& draw:scene.draws) {
        if(draw.indexCount<=3)continue; // Includes the stage's reserved slots.
        const auto& material=scene.materials[draw.material];
        if(material.shader>=0||!material.doubleSided)continue;
        if(material.blend)blended=true;
        else solid=true;
        if(solid&&blended)return true;
    }
    return false;
}
} // namespace raster
