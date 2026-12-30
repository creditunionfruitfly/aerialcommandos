#include "shore-table.slang"

// A grazing pixel may cover several alternating banks. Let both surfaces
// approach the same wet silt only where a single centre sample loses them.
float wetShore(inout MaterialSurface s, float span2, float grade, float coverage) {
    if (span2 <= sea_shore_span_m.x * sea_shore_span_m.x || abs(grade) >= sea_shore_grade_m.y) return 0;
    float wide = smoothstep(sea_shore_span_m.x, sea_shore_span_m.y, sqrt(span2));
    float low = 1 - smoothstep(sea_shore_grade_m.x, sea_shore_grade_m.y, abs(grade));
    float wet = wide * low * coverage;
    s.color = lerp(s.color, sea_shore_silt, wet);
    s.normal = lerp(s.normal, float3(0, 1, 0), wet);
    s.roughness = lerp(s.roughness, sea_shore_roughness, wet);
    s.metallic *= 1 - wet;
    return wet;
}
