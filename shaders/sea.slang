// parameters = match seconds, absolute east/south grid center, quality index.
// Projected wave vectors are integral cycles on a common phase lattice.
struct SeaWave {
    float east, south, k, phase, q, lake, gulf, slow, fast;
};
#include "wave-table.slang"

float2 seaGrid(float2 rest, float4 params) {
    return frac(params.yz / sea_period_m) * sea_period_m + rest;
}

float gulfWeight(float2 rest, float4 params) {
    return smoothstep(sea_inner_m, sea_outer_m, length(rest + params.yz));
}

// Components are vertical displacement and its quadrature. Each sea state
// keeps its own dispersion in the transition belt between lake and coast.
float2 crestMotion(SeaWave w, float2 p, float t, float openSea) {
    float phase = w.k * dot(p, float2(w.east, w.south)) + w.phase;
    float a = phase - w.slow * t;
    float b = phase - w.fast * t;
    if (openSea <= 0) return w.lake * float2(sin(a), cos(a));
    if (openSea >= 1) return w.gulf * float2(sin(b), cos(b));
    return lerp(w.lake * float2(sin(a), cos(a)), w.gulf * float2(sin(b), cos(b)), openSea);
}

void materialVertex(MaterialVertexInput i, inout MaterialVertex v) {
    float2 p = seaGrid(i.position.xz, i.parameters);
    float openSea = gulfWeight(i.position.xz, i.parameters);
    float nearField = 1 - smoothstep(sea_detail_m, sea_level_m, length(i.position.xz));
    float3 shift = float3(0);
    if (nearField > 0) {
        [unroll] for (int j = 0; j < sea_count; ++j) {
            SeaWave w = sea_waves[j];
            float2 pulse = crestMotion(w, p, i.parameters.x, openSea);
            shift += float3(w.east * w.q * pulse.y, pulse.x, w.south * w.q * pulse.y);
        }
    }
    v.position += shift * nearField;
}

void materialSurface(MaterialInput i, inout MaterialSurface s) {
    float t = i.parameters.x;
    float2 p = seaGrid(i.uv, i.parameters);
    float openSea = gulfWeight(i.uv, i.parameters);
    float footprint = max(length(ddx(i.uv)), length(ddy(i.uv)));
    float2 slope = float2(0);
    float crest = 0;
    [unroll] for (int j = 0; j < sea_count; ++j) {
        SeaWave w = sea_waves[j];
        float2 pulse = crestMotion(w, p, t, openSea);
        float strength = w.k * saturate(1 - footprint * w.k * sea_detail_cutoff);
        slope += float2(w.east, w.south) * (pulse.y * strength);
        crest += pulse.x * strength;
    }
    // Snap the capillary pattern to the same grid as the primary waves.
    float turnPerMetre = 6.28318530718 / sea_period_m;
    float2 wind = round(sea_wind.xy * sea_ripple_frequency / turnPerMetre) * turnPerMetre;
    float fine = saturate(1 - footprint * sea_ripple_frequency * sea_detail_cutoff);
    float2 ripple = float2(dot(p, wind), dot(p, float2(-wind.y, wind.x)));
    float2 small = cos(ripple + t * float2(-sea_ripple_speed, sea_wind.z));
    slope = slope * sea_facet_gain + small * fine * sea_ripple_strength;
    Behind floorHit = behind();
    float3 incoming = normalize(floorHit.position - i.position);
    float3 n = normalize(float3(-slope.x, 1, -slope.y));
    s.normal = normalize(n - incoming * max(0, dot(n, incoming) - sea_glancing * incoming.y));
    float depth = max(0, floorHit.depth);
    float lace = saturate(small.x * small.y + sea_mottle);
    float wash = 1 - smoothstep(0, sea_foam_m, depth);
    float swash = 1 - smoothstep(sea_foam_m, sea_spray_m, depth);
    float breaker = smoothstep(sea_crest, sea_crest + sea_crest_width, crest);
    float foam = saturate(wash + lace * (swash * sea_foam_gain + breaker * sea_crest_gain));
    float3 deep = lerp(sea_lake_deep, sea_gulf_deep, openSea);
    float3 shelf = lerp(sea_lake_shelf, sea_gulf_shelf, openSea);
    float3 base = lerp(deep, shelf, exp(-depth / sea_shore_color_m));
    float3 extinction = lerp(sea_lake_absorption, sea_gulf_absorption, openSea);
    s.color = lerp(base * (1 - exp(-max(0, floorHit.distance) * extinction)), sea_foam, foam);
    s.roughness = lerp(sea_roughness, sea_foam_roughness, foam);
    s.metallic = 0;
    s.alpha = 1;
}

float3 materialColor(MaterialInput i, MaterialSurface s, float3 view, float3 lit) {
    float openSea = gulfWeight(i.uv, i.parameters);
    Behind seen = behind();
    if (i.parameters.w >= 1 && seen.depth < sea_refraction_m)
        seen = behindAlong(refract(-view, s.normal, 1 / sea_index), sea_refraction_m);
    float foam = saturate((s.roughness - sea_roughness) / (sea_foam_roughness - sea_roughness));
    float fresnel = pow(1 - saturate(dot(s.normal, view)), 5);
    float3 extinction = lerp(sea_lake_absorption, sea_gulf_absorption, openSea);
    float3 through = exp(-max(0, seen.distance) * extinction);
    return lit + seen.color * through * (1 - fresnel) * (1 - foam);
}
