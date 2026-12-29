// The ordinary RGB texture keeps canopy and field detail in all renderers.
// Only developed NLCD cover carries parcel contrast in the raster pass.
// readSurface has already multiplied the map by the vertex, including its
// alpha. Removing the neutral value gives a weighted, zero-centred signal.
void materialSurface(MaterialInput i, inout MaterialSurface s) {
    float dry = smoothstep(-i.parameters.y, 0, i.local.y);
    float contrast = (s.alpha - i.parameters.w * i.color.a) * i.parameters.x;
    s.color = lerp(i.color.rgb * i.parameters.z, saturate(s.color * (1 + contrast)), dry);
    s.normal = lerp(i.normal, s.normal, dry);
    s.alpha = 1;
}

float3 materialColor(MaterialInput i, MaterialSurface s, float3 view, float3 lit) {
    return lit;
}
