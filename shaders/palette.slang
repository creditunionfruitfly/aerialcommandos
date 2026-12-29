#include "regions.slang"

float bathWeight(float2 absolute) {
    return 1 - smoothstep(sea_spring_m, sea_spring_edge_m, length(absolute - sea_spring.xz));
}

float stillWater(float2 absolute) {
    float eola = 1 - smoothstep(sea_lake_eola_m, sea_lake_edge_m, length(absolute - sea_eola));
    return max(eola, bathWeight(absolute));
}

SeaMedium mixWater(SeaMedium a, SeaMedium b, float blend) {
    SeaMedium m;
    m.deep = lerp(a.deep, b.deep, blend);
    m.shelf = lerp(a.shelf, b.shelf, blend);
    m.absorption = lerp(a.absorption, b.absorption, blend);
    m.reflection = lerp(a.reflection, b.reflection, blend);
    return m;
}

// Read through the same EPSG:3086 chart on either side of an origin shift.
// Never sample the opposite edge of the atlas through the repeat sampler.
SeaMedium waterAt(float2 absolute) {
    float2 uv = (absolute + sea_chart) / sea_extent_m;
    float2 p = saturate(uv) * 2 - 1;
    float2 nw = seaNorthWest(float2(p.x, -p.y));
    float border = .5 / sea_raster_size;
    float coast = hostPicture1.SampleLevel(wrap, clamp(uv, border, 1 - border), 0).r;
    float north = smoothstep(sea_north_start_deg, sea_north_end_deg, nw.x);
    float west = smoothstep(sea_west_start_deg, sea_west_end_deg, nw.y);
    float bend = smoothstep(sea_bend_start_deg, sea_bend_end_deg, nw.x);
    SeaMedium ocean = mixWater(sea_gulf, sea_atlantic, lerp(north, 1, west * bend));
    SeaMedium inland = mixWater(sea_lake, sea_bath, bathWeight(absolute));
    return mixWater(inland, ocean, coast);
}
