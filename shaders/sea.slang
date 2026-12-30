#include "sea-field.slang"
#include "shore.slang"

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
    v.position += seaOffset(i.position.xz, i.parameters);
}

// Private to the current fragment. Use the same path length for the
// attenuated bottom and light scattered back out of the water column.
static float3 visibleBottom;
static float3 reflectionTint;
static float openWater;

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
    float2 dx = ddx(i.uv), dy = ddy(i.uv);
    float span2 = max(dot(dx, dx), dot(dy, dy));
    float footprint = sqrt(span2);
    if (i.parameters.w < 0) {
        float3 pulp = lerp(sea_spray_orange, sea_spray_vivid, i.color.b);
        s.color = i.parameters.w < -1 ? pulp : sea_spray_white;
        s.roughness = sea_spray_roughness;
        s.alpha = step(i.parameters.z, i.position.y);
        return;
    }
#ifdef BEHIND
    // The camera pass supplies both points in the same rebased world space.
    float radius = length(i.position.xz - frame.eyeTime.xz);
#else
    // Depth-only passes have no scene camera and use only the coverage.
    float radius = length(i.uv);
#endif
    float traceWeight = 0;
    if (i.parameters.w >= 1 && radius < sea_trace_end_m) {
        traceWeight = (1 - smoothstep(sea_trace_start_m, sea_trace_end_m, radius))
                    * (1 - smoothstep(sea_trace_wide_m, sea_trace_fade_m, footprint));
    }
    SeaFacet f = seaFacet(i.uv, i.parameters, footprint, radius);
    float2 absolute = seaAnchor(i.parameters) + i.uv;
    float2 turbulence = f.turbulence;
    float4 marks = f.marks;
    float crest = f.crest, still = f.still, lace = f.lace;
    Behind floorHit = behind();
    float3 delta = floorHit.position - i.position;
    float3 incoming = dot(delta, delta) > 0 ? normalize(delta) : float3(0, -1, 0);
    s.normal = seaNormal(f.slope, incoming);
    float depth = max(0, floorHit.depth);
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
    float grain = 1 + sea_shelf_grain * (f.broad + turbulence.y);
    float3 base = lerp(medium.deep, medium.shelf * grain, saturate(seabed * grain));
    base *= 1 + sea_mosaic * (turbulence.x + turbulence.y);
    s.color = lerp(base * (1 - through), sea_foam, foam);
    s.color = lerp(s.color, lerp(sea_spray_orange, sea_spray_vivid, lace), pulp);
    foam = saturate(foam + pulp);
    float rough = lerp(sea_roughness * (1 - sea_sun_glint * turbulence.x), sea_still_roughness, still);
    s.roughness = lerp(rough, sea_foam_roughness, foam);
    s.metallic = 0;
    s.alpha = 1;
    // Retire the bottom and reflection tint together as the wet bank takes over.
    float wet = wetShore(s, span2, depth, 1 - still);
    openWater = (1 - foam) * (1 - wet);
}

float3 materialColor(MaterialInput i, MaterialSurface s, float3 view, float3 lit) {
    if (i.parameters.w < 0) return lit;
    float contrast = (1 - sea_index) / (1 + sea_index);
    float fresnel = lerp(contrast * contrast, 1, pow(1 - saturate(dot(s.normal, view)), 5));
    float3 tint = lerp(float3(1), reflectionTint, fresnel * openWater * sea_reflection_gain);
    return lit * tint + visibleBottom * (1 - fresnel) * openWater;
}
