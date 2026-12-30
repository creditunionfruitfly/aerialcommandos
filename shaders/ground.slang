#include "shore.slang"

// The sampled albedo already includes the vertex colour and its cover
// weight. Recover the neutral grain from green. The signed differences
// in red and blue tint individual roofs and groups of trees.
void materialSurface(MaterialInput i, inout MaterialSurface s) {
    float dry = smoothstep(-i.parameters.y, 0, i.local.y);
    float built = i.color.a;
    float shade = (s.alpha - i.parameters.w * built) * i.parameters.x;
    float3 ground = i.color.rgb * i.parameters.z;
    float3 natural = i.color.rgb * (s.color.g / max(i.color.g, 1e-6));
    float3 roofs = ground + (s.color - natural) * i.parameters.x;
    float3 paint = lerp(natural, roofs, built) + ground * shade;
    s.color = lerp(ground, saturate(paint), dry);
    // Turn the filtered parcel contrast into metres of relief. Its
    // derivatives shrink with the same mip that softens a distant roof.
    // Bound both slopes together so a dark edge cannot turn vertical.
    float3 parcel = float3(i.position.x, shade, i.position.z);
    float3 dx = ddx(parcel), dy = ddy(parcel);
    float3 slope = cross(dx, dy);
    float scale = sign(slope.y) * rsqrt(max(dot(slope, slope), 1e-12));
    float3 developed = i.normal + float3(slope.x, 0, slope.z) * scale;
    s.normal = lerp(i.normal, lerp(s.normal, developed, built), dry);
    wetShore(s, max(dot(dx.xz, dx.xz), dot(dy.xz, dy.xz)), i.local.y, 1);
    s.alpha = 1;
}

float3 materialColor(MaterialInput i, MaterialSurface s, float3 view, float3 lit) {
    return lit;
}
