// Path transport owns Fresnel, the actual path length and Beer-Lambert.
// The material provides one linear source color and one absorption per metre.
// Absolute east/south metres select the same medium as the raster surface.
#include "palette.slang"

bool pathMedium(uint shader, float4 parameters, float3 position, float3 incident, float3 normal,
                float distance, float seconds, out float3 absorption, out float3 scatter,
                out float3 reflection, out float roughness) {
    absorption = float3(0);
    scatter = float3(0);
    reflection = float3(1);
    roughness = 0;
    if (shader != sea_material_slot || parameters.w < 0) return false;
    SeaMedium medium = waterAt(position.xz);
    float depth = max(0, distance) * saturate(abs(dot(incident, normal)));
    absorption = medium.absorption;
    scatter = lerp(medium.deep, medium.shelf, exp(-depth / sea_medium_shelf_m));
    reflection = lerp(float3(1), medium.reflection, sea_medium_filter);
    roughness = lerp(sea_medium_roughness, sea_still_roughness, stillWater(position.xz));
    return true;
}
