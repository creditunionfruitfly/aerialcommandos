// Path transport owns Fresnel, the actual path length and Beer-Lambert.
// The material provides one linear source color and one absorption per metre.
// Absolute east/south metres select the same medium as the raster surface.
#include "sea-field.slang"
#define PATH_DISPLACEMENT 1

// Refinement probes need only the shift. Resolve the direction of the
// optical normal once, at the final hit. The original plane may be elevated.
float3 pathOffset(uint shader, float4 parameters, float3 absolutePosition, float3 eye, float seconds) {
    if (shader != sea_material_slot || parameters.w < 0) return float3(0);
    return seaOffset(absolutePosition.xz - seaAnchor(parameters), parameters);
}

float3 pathDisplacement(uint shader, float4 parameters, float3 absolutePosition, float3 eye,
                        float seconds, float footprint, out float3 normal) {
    normal = float3(0, 1, 0);
    if (shader != sea_material_slot || parameters.w < 0) return float3(0);
    float2 rest = absolutePosition.xz - seaAnchor(parameters);
    float3 offset = seaOffset(rest, parameters);
    float3 delta = absolutePosition - eye + offset;
    SeaFacet f = seaFacet(rest, parameters, footprint, length(delta.xz));
    float3 incoming = dot(delta, delta) > 0 ? normalize(delta) : float3(0, -1, 0);
    normal = seaNormal(f.slope, incoming);
    return offset;
}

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
