#include "crossing.hpp"
#include "materials.hpp"
#include "bridge_details.hpp"
#include "bridge_colors.hpp"

namespace world::detail {
namespace {
namespace b = bridge_layout;
namespace d = bridge_details;
namespace c = bridge_colors;
using tampa::Section;
constexpr float half = b::width_m * .5f;

// Tapered piers and box-section fixtures, oriented to their road section.
void column(Batch& shape, const Section& f, float x, float bottom, float top,
            vec2 foot, vec2 cap, vec3 color, float z = 0) {
    const auto corners = [&](float y, vec2 size) {
        const auto a = size.x * .5f, k = size.y * .5f;
        return std::array{f.site(x-a, y, z-k), f.site(x+a, y, z-k),
                          f.site(x+a, y, z+k), f.site(x-a, y, z+k)};
    };
    const auto lo = corners(bottom, foot), hi = corners(top, cap);
    for (unsigned i = 0; i < 4; ++i) {
        const auto j = (i+1)%4;
        shape.quad(lo[i], hi[i], hi[j], lo[j], color);
    }
    shape.quad(hi[3], hi[2], hi[1], hi[0], color);
    shape.quad(lo[0], lo[1], lo[2], lo[3], color);
}

void stripe(Batch& shape, const Section& a, const Section& z, float x, float w, float h, vec3 color) {
    const auto l = x - .5f*w, r = x + .5f*w;
    shape.quad(a.point(l,h), z.point(l,h), z.point(r,h), a.point(r,h), color);
}

void guard(Batch& shape, const Section& a, const Section& z, float x, float w, float y, float h, vec3 color) {
    const auto l = x - .5f*w, r = x + .5f*w;
    stripe(shape, a, z, x, w, y + h, color);
    shape.quad(a.point(r,y+h), z.point(r,y+h), z.point(r,y), a.point(r,y), color);
    shape.quad(a.point(l,y), z.point(l,y), z.point(l,y+h), a.point(l,y+h), color);
}

void viaduct(Batch& stone, Batch& road, const Section& a, const Section& z) {
    const auto rim = [](const Section& f) {
        const auto bottom = -tampa::deckDepth(f.s), w = .5f*b::box_m;
        return std::array{f.point(half, 0), f.point(half, -b::skin_m), f.point(w, bottom),
                          f.point(-w, bottom), f.point(-half, -b::skin_m), f.point(-half, 0)};
    };
    const auto p = rim(a), q = rim(z);
    const auto shade = 1.f + noise(int(a.s), int(z.s)) * d::shade;
    for (std::size_t i = 1; i < p.size(); ++i)
        stone.quad(p[i-1], q[i-1], q[i], p[i], shade * (i == 1 || i == 5 ? c::warm : c::concrete));
    stripe(road, a, z, 0, b::width_m, 0, c::road);
    guard(stone, a, z, 0, d::median_m, 0, b::rail_m, c::warm);
    for (const auto sign : {-1.f, 1.f}) {
        guard(stone, a, z, sign * (half - .5f * d::curb_m), d::curb_m, 0, b::rail_m, c::concrete);
        const float offset = d::lane_center_m;
        for (const auto edge : {-1.f, 1.f}) {
            const float x = sign * (offset + edge * d::lane_width_m);
            stripe(road, a, z, x, d::line_m, d::paint_y_m, edge > 0 ? c::white : c::line);
        }
    }
}

void bank(Batch& fill, const Section& a, const Section& z) {
    const auto edge = [](const Section& p) {
        const float width = half + d::bank_shoulder_m;
        const float h = -tampa::deckDepth(p.s);
        return std::array{p.site(-width - d::bank_skirt_m, -b::seaward_m), p.point(-width, h),
                          p.point(width, h), p.site(width + d::bank_skirt_m, -b::seaward_m)};
    };
    const auto first = edge(a), last = edge(z);
    for (std::size_t i = 1; i < first.size(); ++i)
        fill.quad(first[i-1], last[i-1], last[i], first[i], i == 2 ? c::shell : c::slope);
}

void pier(Batch& stone, const Section& f, float offset, vec2 size) {
    const auto top = f.at.y - tampa::deckDepth(f.s);
    const auto foot = size * d::foot_spread;
    const auto neck = size * vec2(d::pier_taper, 1);
    const auto upper = std::max(top - d::pier_neck_m, d::low_y_m);
    column(stone, f, offset, -b::seaward_m, b::foot_height_m, foot, foot, c::salt);
    column(stone, f, offset, b::foot_height_m, upper, size, neck, c::concrete);
    column(stone, f, offset, upper, top, neck, size, c::warm);
    column(stone, f, offset, top - d::collar_m, top + d::collar_m, size, size + d::collar_m, c::shade);
    column(stone, f, offset, -d::pier_sill_m, d::pier_sill_m, foot+d::collar_m, foot, c::algae);
}

void tower(Batch& stone, const Section& f) {
    const float top = bridge_facts::height_m;
    const vec2 base{b::mast_foot_m, b::mast_length_m}, cap{b::mast_top_m, b::mast_length_m * d::pylon_batter};
    const auto foundation = f.site(0, 0);
    stone.rod(foundation - up*b::seaward_m, foundation + up*d::jetty_height_m,
              d::foundation_radius_m, d::foundation_radius_m, c::salt, int(d::ring_segments), true);
    stone.rod(foundation - up*d::collar_m, foundation + up*d::collar_m,
              d::rock_ring_m, d::foundation_radius_m, c::slate, int(d::ring_segments));
    column(stone, f, 0, f.at.y, top, base, cap, c::warm);
    column(stone, f, 0, top, top + d::cap_m, cap, cap * d::crown_taper, c::white);
    for (float side : {-1.f, 1.f}) {
        const auto foot = f.point(side * base.x*.5f, b::rail_m);
        const auto head = f.site(side * cap.x*.5f, top);
        stone.rod(foot, head, d::mast_flute_m, d::stud_radius_m, c::concrete, int(d::facets));
    }
}

void dolphins(Batch& stone, const Section& f) {
    for (float side : {-1.f, 1.f}) {
        for (int i = 0; i < int(d::fender_count); ++i) {
            const float u = float(i) - .5f * (d::fender_count - 1);
            const float lateral = side * (d::fender_distance_m - u*u*d::fender_radius_m);
            const float station = u * d::fender_step_m;
            const auto foot = f.site(lateral, -b::seaward_m, station);
            const auto top = f.site(lateral, d::jetty_height_m, station);
            stone.rod(foot, top, d::fender_radius_m, d::fender_radius_m, c::concrete, int(d::ring_segments), true);
            stone.rod(top - up*d::pier_sill_m, top - up*d::collar_m, d::fender_radius_m+d::groove_m,
                      d::fender_radius_m+d::groove_m, c::shade, int(d::ring_segments));
        }
    }
}

void lamp(Batch& poles, const Section& f, float side) {
    const float x = side * (half - .5f*d::curb_m);
    const auto p = f.point(x, b::rail_m), stem = p + up * d::lamp_height_m;
    const auto light = stem + up * d::lamp_tilt_m - f.right * (side*d::lamp_arm_m);
    poles.rod(p, stem, d::lamp_radius_m, d::lamp_radius_m*d::lamp_taper, c::galvanized, int(d::facets));
    poles.rod(stem, light, d::lamp_radius_m*d::lamp_taper,
              d::lamp_radius_m*d::lamp_taper, c::galvanized, int(d::facets));
    const auto head = vec2(d::hood_m*2.f, d::hood_m);
    column(poles, f, x-side*d::lamp_arm_m, light.y-d::cap_m, light.y, head, head, c::glass);
}

void finish(Batch& paint, Batch& steel, const Section& a, const Section& z) {
    for (const auto sign : {-1.f, 1.f}) {
        const auto x = sign * (half - d::curb_m);
        guard(steel, a, z, x, d::cap_m, b::rail_m, d::cap_m, c::galvanized);
        for (float wing : {-1.f, 1.f}) {
            const auto lane = sign * (d::lane_center_m + wing * d::lane_width_m*.5f);
            for (float track : {-1.f, 1.f})
                stripe(paint, a, z, lane + track*d::tire_m, d::tire_m, d::scuff_y_m, c::wear);
        }
    }
}
} // namespace

Scene bridge() {
    Batch stone, road, cables;
    stone.repeat = road.repeat = d::repeat_m;
    const auto& stations = tampa::stations();
    for (std::size_t i = 1; i < stations.size(); ++i) {
        const auto& a = stations[i-1];
        const auto& z = stations[i];
        viaduct(stone, road, a, z);
        if (std::abs(a.s) >= tampa::bank(a.s)) bank(stone, a, z);
    }
    tampa::piers([&](const Section& at, bool main, bool split) {
        if (split) {
            for (float x : {-d::lower_offset_m, d::lower_offset_m})
                pier(stone, at, x, {d::lower_span_m, d::pier_length_m});
        } else if (main) {
            pier(stone, at, 0, {b::slab_width_m, b::slab_depth_m});
            tower(stone, at);
            dolphins(stone, at);
        } else pier(stone, at, 0, {d::pier_width_m, d::pier_length_m});
    });
    tampa::stays([&](vec3 a, vec3 z) {
        cables.rod(a, z, b::stay_radius_m, b::stay_radius_m,
                   c::yellow, int(d::facets));
    });
    MeshBuilder mesh;
    const auto concrete = aggregate(mesh, unsigned(d::texture_edge), true);
    stone.submit(mesh, {.name="Cast spans", .roughness=d::concrete_roughness}, concrete);
    road.submit(mesh, {.name="Road surface", .roughness=d::asphalt_roughness}, concrete);
    cables.submit(mesh, {.name="Sunlit stays", .emissive=c::gold*d::emission,
                          .roughness=d::cable_roughness, .metallic=d::metallic});
    return mesh.finish();
}

Scene bridgeFinish() {
    Batch poles, paint;
    const auto& stations = tampa::stations();
    for (std::size_t i = 1; i < stations.size(); ++i)
        finish(paint, poles, stations[i-1], stations[i]);
    for (float s = stations.front().s; s + d::dash_m < stations.back().s; s += d::pitch_m) {
        const auto a = tampa::section(s), z = tampa::section(s + d::dash_m);
        for (const auto side : {-1.f, 1.f})
            stripe(paint, a, z, side*d::lane_center_m, d::line_m, d::paint_y_m, c::white);
    }
    for (float s = stations.front().s; s + d::joint_width_m < stations.back().s; s += d::joint_pitch_m) {
        const auto a = tampa::section(s), z = tampa::section(s + d::joint_width_m);
        stripe(paint, a, z, 0, b::width_m, d::paint_y_m + d::scuff_y_m, c::slate);
    }
    int sign = 1;
    for (float s = stations.front().s; s < stations.back().s; s += d::lamp_pitch_m) {
        lamp(poles, tampa::section(s), float(sign));
        sign = -sign;
    }
    tampa::stays([&](vec3 a, vec3 z) {
        const auto direction = glm::normalize(a-z);
        poles.rod(z - direction*d::terminal_m, z + direction*d::terminal_m,
                  d::sleeve_radius_m, d::sleeve_radius_m, c::steel, int(d::facets), true);
        poles.rod(z + direction*d::terminal_m, z + direction*(2*d::terminal_m),
                  d::sleeve_radius_m, b::stay_radius_m, c::gold, int(d::facets));
    });
    Random rng{std::uint32_t(d::seed)};
    for (float s : {-tampa::halfSpan, tampa::halfSpan}) {
        const auto f = tampa::section(s);
        const auto mast = f.site(0, bridge_facts::height_m + d::cap_m);
        poles.rod(mast, mast + up*d::beacon_m, d::stud_radius_m,
                  d::stud_radius_m, c::beacon, int(d::facets), true);
        for (unsigned k = 0; k < unsigned(d::rock_count); ++k) {
            const auto axis = circle(rng.unit() * turn);
            const auto p = f.site(0,0) + horizontal(axis * rng.range(d::foundation_radius_m, d::rock_ring_m));
            const auto radius = d::rock_radius_m * rng.range(d::pier_taper, d::foot_spread);
            const auto crown = p + up * rng.range(d::cap_m, d::pier_sill_m);
            poles.rod(p-up*radius, crown, radius, radius*d::pylon_batter,
                      glm::mix(c::slate, c::salt, rng.unit()), int(d::facets), true);
        }
    }
    MeshBuilder builder;
    paint.submit(builder, {.name="Lane markings", .roughness=d::asphalt_roughness});
    poles.submit(builder, {.name="Steel fittings", .roughness=d::steel_roughness, .metallic=d::metallic});
    return builder.finish();
}
} // namespace world::detail
