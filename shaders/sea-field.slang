// parameters = match seconds, packed grid center (east/south), quality index.
// The preset fraction stores marks at .5 and a high-eye fade in [0, .25].
// Negative quality marks a temporary crown and its droplets.
// Projected wave vectors are integral cycles on a common phase lattice.
struct SeaWave {
    float east, south, k, phase, q, lake, gulf, slow, fast;
};
#include "wave-table.slang"
#include "palette.slang"

float seaHigh(float4 params) {
    return saturate(frac(2 * params.w) * 2);
}

// A moving grid stores the midpoint between its snapped anchor and the
// continuous focus. Even at a half-step this stays within a quarter step
// of the correct anchor, clear of differences in tie breaking. Fully flat
// water (including the elevated lake) stores its exact origin instead.
float2 seaAnchor(float4 params) {
    if (seaHigh(params) == 1) return params.yz;
    return round(params.yz / sea_anchor_step_m) * sea_anchor_step_m;
}

float2 seaGrid(float2 rest, float4 params) {
    return frac(params.yz / sea_period_m) * sea_period_m + rest;
}

float gulfWeight(float2 rest, float4 params) {
    return smoothstep(sea_inner_m, sea_outer_m, length(rest + params.yz));
}

// Sample the long wave groups in absolute metres. Only the shorter carrier
// phases wrap. Buoyancy, raster and ray hits use the same moving fronts.
float3 groupPhase(float2 at, float t) {
    float3 world = float3(at, -t);
    return float3(dot(world, sea_front_east), dot(world, sea_front_south), dot(world, sea_front_wide));
}

float2 groupBend(float3 wave) {
    return wave.xy * sea_bend_m.xy + float2(wave.z, -wave.z) * sea_bend_m.z;
}

float2 groupStrength(float3 wave) {
    float base = sea_envelope.x + sea_envelope.y * wave.z;
    float side = sea_envelope.z * wave.x * wave.y;
    return float2(base + side, base - side);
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

// Both renderers receive the undeformed grid point in local metres. The
// match clock is carried by the material, including in paused photographs.
float3 seaOffset(float2 rest, float4 params) {
    float high = seaHigh(params);
    if (high == 1) return float3(0);
    float2 anchor = seaAnchor(params);
    float2 focus = (params.yz - anchor) * 2;
    params.yz = anchor;
    float3 fronts = sin(groupPhase(rest + params.yz, params.x));
    float2 p = seaGrid(rest, params) + groupBend(fronts);
    float2 gain = groupStrength(fronts);
    float openSea = gulfWeight(rest, params);
    float nearField = 1 - smoothstep(sea_detail_m, sea_level_m, length(rest - focus));
    float3 shift = float3(0);
    if (nearField > 0) {
        [unroll] for (int j = 0; j < sea_count; ++j) {
            SeaWave w = sea_waves[j];
            float2 pulse = crestMotion(w, p, params.x, openSea) * (w.east > 0 ? gain.x : gain.y);
            shift += float3(w.east * w.q * pulse.y, pulse.x, w.south * w.q * pulse.y);
        }
    }
    return shift * (nearField * (1 - high)) * (1 - stillWater(rest + params.yz));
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

struct SeaFacet {
    float2 slope, turbulence;
    float4 marks;
    float broad, crest, lace, still;
};

// The grid moves in steps. Filter it by the horizontal range from the eye,
// keeping wave phase, wake lookups and the coast in their original frames.
SeaFacet seaFacet(float2 rest, float4 params, float footprint, float radius) {
    params.yz = seaAnchor(params);
    float angular = params.w < 1 ? sea_footprint_scale.x :
                    (params.w < 2 ? sea_footprint_scale.y : sea_footprint_scale.z);
    footprint = max(footprint, radius * angular);
    float t = params.x;
    float2 absolute = params.yz + rest;
    float3 phase = groupPhase(absolute, t);
    float3 fronts = sin(phase);
    float2 p = seaGrid(rest, params) + groupBend(fronts);
    float2 gain = groupStrength(fronts);
    float openSea = gulfWeight(rest, params);
    float still = stillWater(absolute);
    float2 slope = float2(0);
    float crest = 0;
    // The table is sorted long to short. Once a wavelength has vanished
    // under this footprint there are no smaller scales left to evaluate.
    [loop] for (int j = 0; j < sea_count; ++j) {
        SeaWave w = sea_waves[j];
        float strength = w.k * saturate(1 - footprint * w.k * sea_detail_cutoff);
        if (strength <= 0) break;
        float2 pulse = crestMotion(w, p, t, openSea) * (w.east > 0 ? gain.x : gain.y);
        slope += float2(w.east, w.south) * (pulse.y * strength);
        crest += pulse.x * strength;
    }
    // Transform the carrier normals with the same bend as the mesh.
    float3 scale = sea_bend_m * cos(phase);
    float2 wide = scale.z * sea_front_wide.xy;
    slope += (scale.x * sea_front_east.xy + wide) * slope.x
           + (scale.y * sea_front_south.xy - wide) * slope.y;
    float2 drift = sea_wind.xy * (t * sea_wind.z);
    // Carry the broad reflection and the gusts together. Smaller glints
    // slip through them at their own pace as the camera approaches.
    float2 band = p - drift;
    float3 broad = seaPatch(band, sea_broad, footprint);
    float3 gust = seaPatch(band + sea_bend_m.y * broad.yz, sea_gust, footprint);
    float3 flecks = seaPatch(p + gust.yz * sea_breakup - slope - drift * sea_wind_shear, sea_fleck, footprint);
    float2 turbulence = float2(broad.x + gust.x, flecks.x);
    float turnPerMetre = 6.28318530718 / sea_period_m;
    float2 wind = round(sea_wind.xy * sea_ripple_frequency / turnPerMetre) * turnPerMetre;
    float2 crossWind = round(float2(-wind.y, wind.x) * sea_ripple_cross.x / turnPerMetre) * turnPerMetre;
    float fine = saturate(1 - footprint * sea_ripple_frequency * sea_detail_cutoff);
    float2 small = float2(0);
    if (fine > 0) {
        // Overlapping wind patches shear the fine crests. The cross ripple is
        // deliberately weaker than these two independently drifting slopes.
        float2 flow = p + flecks.yz * sea_micro_drift.z;
        float3 choplets = seaPatch(flow - drift * sea_micro_drift.x, sea_choplets, footprint);
        float3 grain = seaPatch(flow + drift * sea_micro_drift.y, sea_grain, footprint);
        float2 ripple = float2(dot(flow, wind), dot(flow, crossWind));
        ripple += t * float2(-sea_ripple_speed, sea_wind.z) + (turbulence + slope + choplets.yz) * sea_breakup;
        small = sea_fine_gain.x * choplets.yz + sea_fine_gain.y * grain.yz
              + sea_fine_gain.z * cos(ripple + sea_ripple_cross.y * sin(ripple.yx));
    }
    // Resolve long waves at every detail level. The smaller wind chop
    // changes only optical normals, leaving the displacement table intact.
    float2 chop = broad.yz * sea_chop.x + gust.yz * sea_chop.y + flecks.yz * sea_chop.z;
    slope *= sea_facet_gain * lerp(sea_distant_facets, 1, fine);
    slope += chop + small * fine * sea_ripple_strength;
    slope *= (1 + sea_gust_gain * turbulence.x) * (1 - still);
    float4 marks = float4(0);
    if (frac(params.w) >= .5) marks = waterMarks(rest);
    if (marks.a > 0) {
        float dx = sea_wake_width_m / sea_wake_pixels;
        float2 outer = float2(waterMarks(rest + float2(dx, 0)).a, waterMarks(rest + float2(0, dx)).a);
        slope += (outer - marks.a) * sea_spray_slope_gain;
    }
    SeaFacet f;
    f.slope = slope;
    f.turbulence = turbulence;
    f.marks = marks;
    f.broad = broad.x;
    f.crest = crest;
    f.lace = saturate(small.x * small.y * fine + sea_mottle + turbulence.y);
    f.still = still;
    return f;
}

float3 seaNormal(float2 slope, float3 incoming) {
    float3 n = normalize(float3(-slope.x, 1, -slope.y));
    return normalize(n - incoming * max(0, dot(n, incoming) - sea_glancing * incoming.y));
}
