#include "detail.hpp"
#include "airfield.hpp"
#include "geo.hpp"
#include "materials.hpp"
#include "grass.hpp"
#include "loofah_service.hpp"
#include "runway.hpp"
#include "surface.hpp"
#include "structures.hpp"

namespace world::detail {
namespace {
namespace a = airfield;
namespace s = surface;
constexpr float field = runway::center.y - a::apron_drop_m;
constexpr float top = runway::center.y;
constexpr float paint = top + a::paint_height_m;
constexpr float halfWidth = runway::width_m * .5f;
constexpr float end = runway::length_m * .5f;
constexpr float track = a::taxi_width_m * .5f;

void terrain(Batch& bed) {
    // Share vertices on every ring, including the wrap. Include the exact three
    // breaks of the analytic collision profile along every spoke.
    const auto spokes = unsigned(a::segments);
    std::vector<float> radii;
    for (unsigned i = 1; i <= unsigned(a::row_count); ++i)
        radii.push_back(a::plateau * float(i) / a::row_count);
    for (int i = 1; i <= int(loofah_cover::rim_loops); ++i)
        radii.push_back(std::lerp(a::plateau, a::sand, float(i) / loofah_cover::rim_loops));
    radii.insert(radii.end(), {a::sand + a::shore_width, a::water - a::shore_width, a::water});
    const auto point = [&](vec2 p, float r) {
        const auto uv = grass::uv(p);
        const auto v = horizontal(p, loofah::elevation(r));
        bed.mesh.vertices.push_back({v, up, uv, {1, 0, 0, 1}, {grass::tint(p, r), 1}});
    };
    Random scatter{std::uint32_t(a::seed)};
    point({}, 0);
    for (const float r : radii) {
        const auto base = bed.next();
        for (unsigned j = 0; j < spokes; ++j) {
            const float da = r < a::plateau ? (scatter.unit() - .5f) * loofah_cover::angle_scatter : 0.f;
            const float dr = r < a::plateau ? (scatter.unit() - .5f) * loofah_cover::radial_scatter / a::row_count : 0.f;
            point((r + dr) * loofah::shore(turn * (float(j) + da) / float(spokes)), r + dr);
            const unsigned i = base + j, k = base + (j + 1) % spokes;
            if (base == 1) {
                bed.face(0, k, i);
            } else {
                bed.face(i - spokes, k - spokes, i);
                bed.face(i, k - spokes, k);
            }
        }
    }
}

void runwayNumber(Batch& markings, float side, float offset, int mask) {
    const float stroke = s::digit_stroke_m, width = s::digit_width_m, height = s::digit_length_m;
    for (int part = 0; part < 7; ++part) {
        if (!(mask & (1 << part))) continue;
        const bool cross = part == 0 || part == 3 || part == 6;
        const float dx = cross ? 0.f : (part == 1 || part == 2 ? 1.f : -1.f) * (width - stroke) * .5f;
        const float dz = part == 6 ? 0.f : (part == 0 || part == 1 || part == 5 ? -1.f : 1.f)
                                            * (height - stroke) * (cross ? .5f : .25f);
        const vec3 center{side * (offset + dx), paint, side * (end - s::digit_offset_m + dz)};
        markings.slab(center, cross ? width : stroke, cross ? stroke : (height - stroke) * .5f, a::paint);
    }
}

void threshold(Batch& markings, float side) {
    const float inset = a::edge_clearance_m + a::curb_width_m;
    const float pitch = (halfWidth - inset) / a::threshold_count;
    const float threshold = end - a::end_clearance_m;
    markings.slab({0, paint, side * threshold}, runway::width_m - inset * 2, a::curb_width_m, a::paint);
    for (float left : {-1.f, 1.f}) {
        for (int j = 0; j < int(a::threshold_count); ++j) {
            const float x = left * (float(j) + .5f) * pitch;
            const float z = side * (threshold - a::threshold_depth_m * .5f - a::edge_clearance_m);
            markings.slab({x, paint, z}, pitch * s::piano_width, a::threshold_depth_m, a::paint);
        }
        const float x = s::marker_inset_m * left;
        markings.slab({x, paint, side * (end - a::aim_offset_m)}, a::aim_width_m, a::aim_length_m, a::paint);
        for (int row = 0; row < int(s::marker_rows); ++row) {
            const float z = side * (end - a::aim_offset_m - float(row + 1) * s::marker_pitch_m);
            for (int i = 0; i < int(s::marker_rows) - row; ++i) {
                const float lateral = x + left * s::marker_step_m * float(i);
                markings.slab({lateral, paint, z}, s::marker_width_m, s::marker_length_m, a::paint);
            }
        }
    }
    // Seven-segment strokes, facing the approaching pilot. Northbound 36 and southbound 18.
    runwayNumber(markings, side, -s::digit_pitch_m * .5f, side > 0 ? 0b1001111 : 0b0000110);
    runwayNumber(markings, side, s::digit_pitch_m * .5f, side > 0 ? 0b1111101 : 0b1111111);
}

void airside(Batch& asphalt, Batch& markings, Batch& wear) {
    asphalt.repeat = a::aggregate_scale;
    // Separate asphalt, shoulder and paint depths keep their edges stable in the cockpit.
    asphalt.slab({0, field + a::apron_drop_m * .5f, 0}, runway::width_m + a::shoulder_m * 2,
                 runway::length_m + a::shoulder_m * 2, a::taxi);
    const int cols = int(std::ceil(runway::width_m / s::panel_width_m));
    const int rows = int(std::ceil(runway::length_m / s::panel_length_m));
    const float dx = runway::width_m / float(cols), dz = runway::length_m / float(rows);
    for (int j = 0; j < rows; ++j) {
        for (int i = 0; i < cols; ++i) {
            const float x = (float(i) + .5f) * dx - halfWidth;
            const float z = (float(j) + .5f) * dz - end;
            const float weight = glm::smoothstep(0.f, halfWidth, std::abs(x));
            const auto tint = a::blacktop * (1.f - s::runway_darkening * (1.f - weight) + s::tile_shade * noise(i, j));
            asphalt.slab({x, top, z}, dx, dz, tint);
        }
    }
    const float gap = a::stripe_m + a::stripe_gap_m;
    const int marks = int(std::floor((end - a::stripe_end_m) / gap));
    for (int i = -marks; i <= marks; ++i)
        markings.slab({0, paint, gap * float(i)}, a::stripe_width_m, a::stripe_m, a::paint);
    Random random{std::uint32_t(a::seed)};
    for (float side : {-1.f, 1.f}) {
        const float x = side * (halfWidth - a::edge_clearance_m);
        markings.slab({x, paint, 0}, a::curb_width_m, runway::length_m - 2 * a::end_clearance_m, a::paint);
        threshold(markings, side);
        for (int i = 0; i < int(s::rubber_count); ++i) {
            const float wheel = (i % 2 == 0 ? 1.f : -1.f) * random.range(a::stripe_width_m, s::rubber_spread_m);
            const float z = side * (end - s::touchdown_offset_m + random.range(-s::rubber_stretch_m, s::rubber_stretch_m));
            const float width = s::rubber_width_m * random.range(.25f, 1.f);
            const float length = random.range(s::rubber_min_m, s::rubber_max_m);
            const float fade = random.range(0.f, s::rubber_weight);
            wear.slab({wheel, top + a::paint_height_m * .5f, z}, width, length, glm::mix(a::blacktop, a::rubber, fade));
        }
    }
}

void taxiways(Batch& asphalt, Batch& markings) {
    const float y = field + a::apron_drop_m * .35f;
    const float line = y + a::paint_height_m;
    const float r = s::turn_corner_m;
    asphalt.slab(a::apron + up * (field + a::apron_drop_m * .2f), a::apron_size.x, a::apron_size.z, a::concrete);
    asphalt.slab({a::taxi_east_m, y, 0}, a::taxi_width_m, 2 * (a::taxi_half_m + track), a::taxi);
    markings.slab({a::taxi_east_m, line, 0}, s::line_width_m, 2 * (a::taxi_half_m - r), a::ochre);
    for (int i = -2; i <= 2; ++i) {
        const float z = a::taxi_spacing_m * float(i);
        asphalt.stripe({halfWidth, z}, {a::taxi_east_m - track, z}, a::taxi_width_m, y, a::taxi);
        markings.stripe({halfWidth, z}, {a::taxi_east_m - r, z}, s::line_width_m, line, a::ochre);
        for (float sign : {-1.f, 1.f}) {
            if (std::abs(z + sign * r) > a::taxi_half_m) continue;
            vec2 prev{a::taxi_east_m - r, z};
            for (int j = 1; j <= int(s::turn_segments); ++j) {
                const auto arc = circle(turn * .25f * float(j) / s::turn_segments);
                const vec2 p{a::taxi_east_m - r * (1.f - arc.y), z + sign * r * (1.f - arc.x)};
                markings.stripe(prev, p, s::line_width_m, line, a::ochre);
                prev = p;
            }
        }
        markings.slab({s::hold_east_m, line, z}, s::line_width_m, a::taxi_width_m, a::ochre);
        for (float offset = -track; offset < track - s::hold_length_m; offset += 2 * s::hold_length_m)
            markings.slab({s::hold_east_m - s::hold_offset_m, line, z + offset + .5f * s::hold_length_m},
                          s::line_width_m, s::hold_length_m, a::ochre);
    }
    for (int i = 0; i < int(a::hangar_count); ++i) {
        const float z = a::hangar_base.z + float(i) * a::hangar_pitch_m;
        const float door = a::hangar_base.x - a::hangar_size.x * .5f;
        markings.stripe({a::taxi_east_m, z}, {door, z}, s::line_width_m, line, a::ochre);
        for (float side : {-1.f, 1.f})
            markings.stripe({a::apron.x, z + side * a::hangar_size.z * .5f}, {door, z + side * a::hangar_size.z * .5f},
                            s::line_width_m, line, a::paint);
    }
    const float west = -s::road_west_m;
    asphalt.stripe({west, s::road_north_m}, {west, -s::road_north_m}, s::road_width_m, y, a::taxi);
    for (float sign : {-1.f, 1.f}) {
        const float z = sign * s::road_north_m;
        asphalt.stripe({west, z}, {-s::road_extension_m, z}, s::road_width_m, y, a::taxi);
    }
}

void service(Batch& paved, Batch& markings) {
    namespace yard = loofah_service;
    namespace b = structures;
    const float deck = field + a::apron_drop_m * .42f;
    const auto pad = [&](vec3 center, vec3 size) {
        paved.slab(center + up * (deck + a::apron_drop_m * .12f), size.x, size.z, a::concrete);
    };
    const auto pave = [&](vec2 start, vec2 finish, float width) {
        paved.stripe(start, finish, width, deck, a::taxi);
        const auto along = glm::normalize(finish - start);
        const auto side = vec2(along.y, -along.x);
        for (float sign : {-1.f, 1.f}) {
            const auto offset = side * (.5f * width - yard::edge_line_m) * sign;
            markings.stripe(start + offset, finish + offset, yard::edge_line_m, paint, a::paint);
        }
    };
    const float west = -s::road_west_m;
    const float rear = -s::road_extension_m;
    // Close the mess-hall loop, then continue the access road to the radio mast.
    pave({rear, -s::road_north_m}, {rear, s::road_north_m}, yard::road_width_m);
    pave({west, -s::road_north_m}, {west, yard::compound.z}, yard::road_width_m);
    for (int row = 0; row < int(a::barracks_count); ++row) {
        const vec3 home = a::barracks_base + vec3(0, 0, float(row) * a::barracks_pitch_m);
        pad(home, yard::pad_shed);
        pave({home.x,home.z}, {west,home.z}, yard::drive_m);
    }
    pad(b::tank_position, yard::pad_tank);
    pave({b::tank_position.x,b::tank_position.z}, {west,b::tank_position.z}, yard::drive_m);
    pad(yard::compound, yard::compound_size);
    pad(yard::fuel, yard::fuel_pad);
    pave({yard::fuel.x, yard::fuel.z}, {yard::fuel.x, a::apron.z - .5f * a::apron_size.z}, yard::road_width_m);
    pad(a::tower_base, yard::pad_tower);
    const float limit = a::apron.z + a::apron_size.z * .5f;
    const float x = yard::drive_tower.x;
    const float z = yard::drive_tower.z;
    pave({x, limit}, {x, z}, yard::road_width_m);
    paved.slab({x, deck, z},yard::road_width_m,yard::road_width_m,a::taxi);
    pave({x,z}, {a::tower_base.x, z}, yard::road_width_m);
    for (int i = 0; i <= int(yard::bay_count); ++i) {
        const float dx = (float(i) - yard::bay_count * .5f) * yard::bay_spacing_m;
        const float stop = a::tower_base.z + (yard::pad_tower.z - yard::bay_span_m) * .5f;
        markings.slab({a::tower_base.x + dx, paint, stop}, yard::edge_line_m, yard::bay_span_m, a::paint);
    }
    // Highlight the apron boundary and individual parking stands on the ramp.
    for (float side : {-1.f,1.f}) {
        const float endZ = a::apron.z + side * (a::apron_size.z * .5f - a::edge_clearance_m);
        markings.slab({a::apron.x, paint, endZ}, a::apron_size.x, s::line_width_m, a::ochre);
    }
    for (int i = 0; i < int(a::hangar_count); ++i) {
        const float bay = a::hangar_base.z + float(i) * a::hangar_pitch_m;
        const float span = 2.f * yard::bay_span_m;
        markings.slab({a::apron.x, paint, bay}, a::aggregate_scale, s::line_width_m, a::paint);
        markings.slab({a::apron.x, paint, bay}, s::line_width_m, span, a::ochre);
        for (float sign : {-1.f, 1.f}) {
            const float zSide = bay + sign * span;
            const vec2 start{a::apron.x + .5f * span, zSide};
            markings.stripe(start, {start.x + span, zSide}, s::line_width_m, paint, a::paint);
            markings.stripe(start, {start.x, zSide - .3f * sign * span}, s::line_width_m, paint, a::paint);
        }
    }
}

struct Lighting {
    Batch bases, white, green, taxi, red;
    void lamp(float x, float z, Batch& batch) {
        const vec3 p{x, world::height(x, z), z};
        const vec3 bulb = p + up * a::edge_light_m;
        bases.rod(p, bulb, s::light_stand_m, s::light_stand_m, a::ochre, int(s::lamp_sides));
        batch.rod(bulb, bulb + up * s::lamp_radius_m, s::lamp_radius_m, s::light_stand_m,
                  a::paint, int(s::lamp_sides), true);
    }
    void build(MeshBuilder& builder) {
        for (float side : {-1.f, 1.f}) {
            for (float z = -end; z <= end; z += a::edge_light_spacing_m)
                lamp(side * (halfWidth + a::edge_clearance_m), z, white);
            for (float z = -a::taxi_half_m; z <= a::taxi_half_m; z += s::lane_lights_m) {
                if (std::abs(std::remainder(z, a::taxi_spacing_m)) > track)
                    lamp(a::taxi_east_m + side * track, z, taxi);
            }
            for (float x = s::gate_step_m; x < halfWidth; x += s::gate_step_m)
                for (float sign : {-1.f, 1.f})
                    lamp(sign * x, side * (end + a::edge_clearance_m), green);
            for (int i = 1; i <= int(s::approach_count); ++i) {
                const float z = side * (end + s::approach_step_m * float(i));
                const int arms = i == int(s::crossbar_count) ? int(s::crossbar_count) : 1;
                for (int j = -arms; j <= arms; ++j) lamp(float(j) * s::approach_lateral_m, z, white);
            }
            // Fixed ground beacons, not a glide-path instrument.
            for (int j = 0; j < int(s::crossbar_count); ++j) {
                const float x = -side * (s::path_light_east_m + s::light_pitch_m * float(j));
                const vec3 p{x, field + s::light_height_m * .5f, side * s::path_light_south_m};
                bases.box(p, {s::light_span_m, s::light_height_m, s::light_depth_m}, a::safety);
                red.box(p + up * s::light_height_m * .5f,
                        {s::light_span_m, s::light_stand_m, s::light_depth_m}, a::paint);
            }
        }
        bases.submit(builder, {.name = "Edge lights", .roughness = s::lamp_roughness, .metallic = s::lamp_metallic});
        white.submit(builder, {.name = "Runway lamps", .emissive = a::light});
        green.submit(builder, {.name = "Threshold lamps", .emissive = a::green_lamp});
        taxi.submit(builder, {.name = "Taxi lamps", .emissive = a::blue_lamp});
        red.submit(builder, {.name = "Field beacons", .emissive = s::beacon});
    }
};
} // namespace

Scene island() {
    MeshBuilder builder;
    Batch bed, asphalt, markings, wear;
    markings.repeat = wear.repeat = a::aggregate_scale;
    terrain(bed);
    taxiways(asphalt, markings);
    service(asphalt, markings);
    airside(asphalt, markings, wear);
    const auto resolution = unsigned(a::tarmac_grain);
    const auto soil = aggregate(builder, resolution, false);
    const auto road = aggregate(builder, resolution, true);
    bed.submit(builder, {.name = "Sedge and sand", .normalScale = s::normal_scale}, soil);
    asphalt.submit(builder, {.name = "Runway aggregate", .normalScale = s::normal_scale}, road);
    wear.submit(builder, {.name = "Tire marks", .roughness = a::roughness}, road);
    markings.submit(builder, {.name = "Striping", .roughness = a::roughness}, road);
    Lighting{}.build(builder);
    return builder.finish();
}
} // namespace world::detail
