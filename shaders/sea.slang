// parameters = match seconds, absolute east/south grid center, quality index.
// The preset fraction stores marks at .5 and a high-eye fade in [0, .25].
// Negative quality marks a temporary crown and its droplets.
// Projected wave vectors are integral cycles on a common phase lattice.
struct SeaWave {
    float east, south, k, phase, q, lake, gulf, slow, fast;
};
#include "wave-table.slang"
#include "palette.slang"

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
    if (i.parameters.w < 0) {
        // A skirt anchored in the water, a free rim and ballistic droplets.
        float t = i.parameters.x;
        float2 horizontal = (2 * i.color.rg - 1) * i.uv.x;
        float3 launch = float3(horizontal.x, i.uv.y, horizontal.y);
        v.position = (i.position + launch * t) * i.parameters.y;
        if (i.uv.y > 0) v.position.y -= .5 * sea_gravity * t * t;
        return;
    }
    float high = saturate(frac(2 * i.parameters.w) * 2);
    if (high == 1) return;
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
    v.position += shift * (nearField * (1 - high)) * (1 - stillWater(i.position.xz + i.parameters.yz));
}

// Periodic, smoothly interpolated wind and bottom patches break up long rows
// of glints. Each octave wraps on the same lattice as the swells.
float seaHash(uint2 cell) {
    uint h = cell.x * 104729u + cell.y * 15485863u;
    h = (h ^ (h >> 16)) * 2654435761u;
    return float((h ^ (h >> 12)) & 65535u) / 65535;
}

// Return centered value and the two analytic slope components. A pair of
// perpendicular integer axes turns each octave without opening a seam at
// a world-origin shift. The slope costs no additional lattice lookups.
float3 seaPatch(float2 p, float3 grid, float footprint) {
    float2 x = grid.xy, y = float2(-x.y, x.x);
    float cells = grid.z;
    float coverage = footprint * cells * length(x) / sea_period_m;
    if (coverage >= 1) return float3(0);
    float2 q = frac(float2(dot(p, x), dot(p, y)) / sea_period_m) * cells;
    uint2 a = min(uint2(q), uint(cells) - 1u);
    uint2 b = uint2(a.x + 1u < uint(cells) ? a.x + 1u : 0u, a.y + 1u < uint(cells) ? a.y + 1u : 0u);
    float2 u = q - float2(a);
    float2 w = u * u * (3 - 2 * u);
    float2 dw = 6 * u * (1 - u);
    float nw = seaHash(a), ne = seaHash(uint2(b.x, a.y));
    float sw = seaHash(uint2(a.x, b.y)), se = seaHash(b);
    float top = lerp(nw, ne, w.x), bottom = lerp(sw, se, w.x);
    float2 gradient = x * (dw.x * lerp(ne - nw, se - sw, w.y)) + y * (dw.y * (bottom - top));
    float fade = 1 - smoothstep(sea_patch_fade, 1, coverage);
    return float3(lerp(top, bottom, w.y) - .5, gradient / length(x)) * fade;
}

float4 waterMarks(float2 rest) {
    float2 uv = rest / sea_wake_width_m + .5;
    float edge = max(abs(uv.x - .5), abs(uv.y - .5)) * sea_wake_pixels;
    float fade = saturate(.5 * sea_wake_pixels - edge - 1);
    if (fade <= 0) return float4(0);
    return hostPicture0.SampleLevel(wrap, uv, 0) * fade;
}

// Private to the current fragment. Use the same path length for the
// attenuated bottom and light scattered back out of the water column.
static float3 visibleBottom;
static float3 reflectionTint;
static float froth;

float3 waterPath(Behind hit, float3 ray, float3 absorption, float traceWeight) {
    float reach = -ray.y > 0 ? max(0, hit.depth) / -ray.y : max(0, hit.distance);
    float3 through = exp(-reach * absorption);
    visibleBottom = hit.color * through;
    // Beyond a pixel of detail approximate the refracted bed as locally
    // flat. March the near ray only where a displacement can be resolved.
    if (traceWeight > 0 && reach < sea_refraction_m) {
        Behind bent = behindAlong(ray, sea_refraction_m);
        float fade = smoothstep(sea_refraction_m * sea_trace_taper, sea_refraction_m, reach);
        float weight = bent.distance < BEHIND_FAR ? traceWeight * (1 - fade) : 0;
        float3 bentThrough = exp(-max(0, bent.distance) * absorption);
        visibleBottom = lerp(visibleBottom, bent.color * bentThrough, weight);
        through = lerp(through, bentThrough, weight);
    }
    return through;
}

void materialSurface(MaterialInput i, inout MaterialSurface s) {
    float footprint = max(length(ddx(i.uv)), length(ddy(i.uv)));
    if (i.parameters.w < 0) {
        float3 pulp = lerp(sea_spray_orange, sea_spray_vivid, i.color.b);
        s.color = i.parameters.w < -1 ? pulp : sea_spray_white;
        s.roughness = sea_spray_roughness;
        s.alpha = step(i.parameters.z, i.position.y);
        return;
    }
    float radius = length(i.uv);
    float angular = i.parameters.w < 1 ? sea_footprint_scale.x :
                    (i.parameters.w < 2 ? sea_footprint_scale.y : sea_footprint_scale.z);
    float traceWeight = 0;
    if (i.parameters.w >= 1 && radius < sea_trace_end_m) {
        traceWeight = (1 - smoothstep(sea_trace_start_m, sea_trace_end_m, radius))
                    * (1 - smoothstep(sea_trace_wide_m, sea_trace_fade_m, footprint));
    }
    footprint = max(footprint, radius * angular);
    float t = i.parameters.x;
    float2 p = seaGrid(i.uv, i.parameters);
    float2 absolute = i.parameters.yz + i.uv;
    float openSea = gulfWeight(i.uv, i.parameters);
    float still = stillWater(absolute);
    float2 slope = float2(0);
    float crest = 0;
    // The table is sorted long to short. Once a wavelength has vanished
    // under this footprint there are no smaller scales left to evaluate.
    [loop] for (int j = 0; j < sea_count; ++j) {
        SeaWave w = sea_waves[j];
        float strength = w.k * saturate(1 - footprint * w.k * sea_detail_cutoff);
        if (strength <= 0) break;
        float2 pulse = crestMotion(w, p, t, openSea);
        slope += float2(w.east, w.south) * (pulse.y * strength);
        crest += pulse.x * strength;
    }
    float2 drift = sea_wind.xy * (t * sea_wind.z);
    float3 broad = seaPatch(p, sea_broad, footprint);
    float3 gust = seaPatch(p - drift, sea_gust, footprint);
    float3 flecks = seaPatch(p - slope - drift * sea_wind_shear, sea_fleck, footprint);
    float2 turbulence = float2(broad.x + gust.x, flecks.x);
    float turnPerMetre = 6.28318530718 / sea_period_m;
    float2 wind = round(sea_wind.xy * sea_ripple_frequency / turnPerMetre) * turnPerMetre;
    float2 crossWind = round(float2(-wind.y, wind.x) * sea_ripple_cross.x / turnPerMetre) * turnPerMetre;
    float fine = saturate(1 - footprint * sea_ripple_frequency * sea_detail_cutoff);
    float2 small = float2(0);
    if (fine > 0) {
        float2 ripple = float2(dot(p, wind), dot(p, crossWind));
        ripple += t * float2(-sea_ripple_speed, sea_wind.z) + (turbulence + slope) * sea_breakup;
        small = cos(ripple + sea_ripple_cross.y * sin(ripple.yx));
    }
    // Resolve long waves at every detail level. The smaller wind chop
    // changes only optical normals, leaving the displacement table intact.
    float2 chop = broad.yz * sea_chop.x + gust.yz * sea_chop.y + flecks.yz * sea_chop.z;
    slope *= sea_facet_gain * lerp(sea_distant_facets, 1, fine);
    slope += chop + small * fine * sea_ripple_strength;
    slope *= (1 + sea_gust_gain * turbulence.x) * (1 - still);
    float4 marks = float4(0);
    if (frac(i.parameters.w) >= .5) marks = waterMarks(i.uv);
    if (marks.a > 0) {
        float dx = sea_wake_width_m / sea_wake_pixels;
        float2 outer = float2(waterMarks(i.uv + float2(dx, 0)).a, waterMarks(i.uv + float2(0, dx)).a);
        slope += (outer - marks.a) * sea_spray_slope_gain;
    }
    Behind floorHit = behind();
    float3 delta = floorHit.position - i.position;
    float3 incoming = dot(delta, delta) > 0 ? normalize(delta) : float3(0, -1, 0);
    float3 n = normalize(float3(-slope.x, 1, -slope.y));
    s.normal = normalize(n - incoming * max(0, dot(n, incoming) - sea_glancing * incoming.y));
    float depth = max(0, floorHit.depth);
    float lace = saturate(small.x * small.y * fine + sea_mottle + turbulence.y);
    float wash = (1 - smoothstep(0, sea_foam_m, depth)) * lerp(sea_strand_froth, 1, lace);
    float swash = 1 - smoothstep(sea_foam_m, sea_spray_m, depth);
    float breaker = smoothstep(sea_crest, sea_crest + sea_crest_width, crest);
    float foam = saturate(wash + lace * (swash * sea_foam_gain + breaker * sea_crest_gain)) * (1 - still);
    float wake = marks.r * (1 + sea_spray_wake_lace * (lace + turbulence.y));
    foam = saturate(foam + sea_spray_foam_gain * (wake + marks.g));
    float pulp = saturate(marks.b * (1 + sea_spray_wake_lace * turbulence.y));
    SeaMedium medium = waterAt(absolute);
    float3 ray = refract(incoming, s.normal, 1 / sea_index);
    float3 through = waterPath(floorHit, ray, medium.absorption, traceWeight);
    reflectionTint = medium.reflection;
    float seabed = exp(-depth / sea_shore_color_m);
    float grain = 1 + sea_shelf_grain * (broad.x + turbulence.y);
    float3 base = lerp(medium.deep, medium.shelf * grain, saturate(seabed * grain));
    base *= 1 + sea_mosaic * (turbulence.x + turbulence.y);
    s.color = lerp(base * (1 - through), sea_foam, foam);
    s.color = lerp(s.color, lerp(sea_spray_orange, sea_spray_vivid, lace), pulp);
    foam = saturate(foam + pulp);
    froth = foam;
    float rough = lerp(sea_roughness * (1 - sea_sun_glint * turbulence.x), sea_still_roughness, still);
    s.roughness = lerp(rough, sea_foam_roughness, foam);
    s.metallic = 0;
    s.alpha = 1;
}

float3 materialColor(MaterialInput i, MaterialSurface s, float3 view, float3 lit) {
    if (i.parameters.w < 0) return lit;
    float contrast = (1 - sea_index) / (1 + sea_index);
    float fresnel = lerp(contrast * contrast, 1, pow(1 - saturate(dot(s.normal, view)), 5));
    float3 tint = lerp(float3(1), reflectionTint, fresnel * (1 - froth) * sea_reflection_gain);
    return lit * tint + visibleBottom * (1 - fresnel) * (1 - froth);
}
