#include "detail.hpp"
#include "airfield.hpp"
#include "geo.hpp"
#include "grass.hpp"
#include "loofah_service.hpp"
#include "plants.hpp"
#include "runway.hpp"
#include "structures.hpp"
#include "sheet.hpp"

namespace world::detail {
namespace {
namespace a = airfield;
namespace c = cladding;
namespace s = structures;
namespace p = plants;
namespace yard = loofah_service;
constexpr float ground = runway::center.y - a::apron_drop_m;
constexpr vec3 east{1, 0, 0}, south{0, 0, 1};

struct Yard {
    Batch walls, steel, glazing, cloth, lights, panels;

    void hangar(vec3 origin, int index) {
        const vec3 size = a::hangar_size;
        const vec3 eave = origin + up * size.y;
        const float depth = size.z * .5f, half = size.x * .5f;
        const float lip = s::fascia_m;
        const float bay = (size.z - 2.f * s::hangar_end_m) / s::hangar_doors;
        const float high = size.y - s::hung_height_m;
        const vec3 front = origin - east * half;
        const vec3 doorColor = index % 2 == 0 ? a::safety : a::sage;
        walls.box(origin + up * size.y * .5f, size, a::sage);
        // Ribbed barrel roof with a fascia facing the taxi lane.
        const auto section = [&](float t) {
            const auto arc = circle(t * turn * .5f);
            return vec3{0, arc.y * s::roof_arc_m, arc.x * depth};
        };
        for (int i = 0; i < int(s::hangar_panels); ++i) {
            const vec3 v = eave + section(float(i) / s::hangar_panels);
            const vec3 w = eave + section(float(i + 1) / s::hangar_panels);
            const vec3 span = east * (half + s::gutter_m);
            const vec3 roof = i % 2 ? a::roof : glm::mix(a::roof, a::white, s::steel_coat);
            const float wear = 1.f - c::roof_wear * (.5f + noise(i,index));
            panels.quad(v-span,v+span,w+span,w-span,roof*wear);
            if (i == int(c::skylight_panel) || i == int(s::hangar_panels-c::skylight_panel)-1) {
                const auto a0 = glm::mix(v,w,.5f-.5f*c::skylight_band);
                const auto a1 = glm::mix(v,w,.5f+.5f*c::skylight_band);
                const auto width = east * c::skylight_span_m*.5f;
                for (int j = 0; j < int(c::skylight_count); ++j) {
                    const auto d = east*((float(j)+.5f-.5f*c::skylight_count)*c::skylight_step_m);
                    const auto p = a0 + d + up*c::skylight_lift_m;
                    const auto q = a1 + d + up*c::skylight_lift_m;
                    glazing.quad(p-width,p+width,q+width,q-width,c::lights);
                    for (const auto base : {p,q})
                        steel.rod(base-width,base+width,c::strut_m,c::strut_m,a::white,4);
                    for (const float t : {-1.f,0.f,1.f})
                        steel.rod(p+width*t,q+width*t,c::strut_m,c::strut_m,a::white,4);
                }
            }
            for (float sign : {-1.f, 1.f}) {
                const vec3 edge = sign * span;
                const vec3 l = sign > 0 ? v : w;
                const vec3 r = sign > 0 ? w : v;
                const vec3 lowLeft = vec3(l.x, eave.y - lip, l.z) + edge;
                const vec3 lowRight = vec3(r.x, eave.y - lip, r.z) + edge;
                walls.quad(lowLeft, lowRight, r + edge, l + edge, a::white);
                steel.rod(v + edge, w + edge, lip * .5f, lip * .5f, a::rail, 5);
            }
            steel.rod(v - span, v + span, s::rib_width_m, s::rib_width_m, a::white, 5);
        }
        // Clerestory and shutters. Leave the seams as dark recesses between broad panels.
        walls.box(front + up * high * .5f, {lip, high, size.z - 2 * s::hangar_end_m}, a::rail);
        for (int i = 0; i < int(s::hangar_doors); ++i) {
            const vec3 sill = front - east * lip + south * (bay * (float(i) + .5f) + s::hangar_end_m - depth);
            const vec3 tint = i == 0 || i == int(s::hangar_doors) - 1 ? a::safety : doorColor;
            panels.box(sill + up * high * .5f, {lip, high, bay - s::hangar_door_gap_m}, tint);
            steel.box(sill-east*lip + up*c::shutter_sill_m,
                      {c::stiffener_m, c::stiffener_m, bay}, c::hoist);
            glazing.box(sill + up * (high + s::glass_height_m * .5f),
                        {lip, s::glass_height_m, bay - s::window_margin_m}, a::glass);
            steel.box(sill - east * lip + up * s::hangar_sill_m,
                      {s::rib_width_m, s::hangar_sill_m, bay - s::hangar_door_gap_m}, a::white);
            for (float z : {-bay * .5f, 0.f})
                steel.box(sill - east * lip + up * high * .5f + south * z,
                          {s::rib_width_m, high, s::rib_width_m}, a::rail);
        }
        const float rail = high + s::glass_height_m;
        const auto braceEnd = front - east*s::gutter_m;
        steel.box(braceEnd + up*rail, {lip, lip, size.z},a::white);
        steel.box(braceEnd + up*(rail+c::rail_height_m), {lip, lip, size.z},a::rail);
        const float count = s::hangar_doors*c::truss_steps;
        for (int i = 0; i < int(count); ++i) {
            const auto low = braceEnd + south*(size.z * (float(i)/count-.5f));
            const auto next = low + south * (size.z/count);
            const auto begin = low + up*(rail+(i%2 ? 0.f : c::rail_height_m));
            const auto end = next + up*(rail+(i%2 ? c::rail_height_m : 0.f));
            steel.rod(begin,end,c::strut_m,c::strut_m,a::rail,4);
        }
        for (float sign : {-1.f,1.f}) {
            for (int i = 0; i < int(c::bollard_count); ++i) {
                const auto foot = front + south*(sign*(depth - s::hangar_end_m))
                                  - east*(s::gutter_m + float(i)*c::bollard_gap_m);
                const float r = c::bollard_radius_m;
                const auto head = foot + up*c::bollard_m;
                steel.rod(foot,head,r,r,a::ochre,6,true);
                steel.rod(head-up*lip,head-up*s::rib_width_m,r+c::strut_m,r+c::strut_m,a::rail,6);
            }
        }
        for (float sign : {-1.f, 1.f}) {
            const auto base = origin + south * depth * sign;
            steel.box(base + up * size.y, {size.x + 2 * lip, lip, lip * 2}, a::white);
            for (float x = -half; x < half; x += s::rib_pitch_m) {
                steel.box(base + east * x + up * size.y * .5f,
                          {s::rib_width_m, size.y, lip}, a::rail);
                glazing.box(base + east * (x + s::rib_pitch_m * .5f) + up * (size.y - s::hung_height_m),
                            {s::rib_pitch_m - s::rib_width_m, s::glass_height_m, s::rib_width_m}, a::glass);
            }
        }
    }

    void lookout() {
        const vec3 base = a::tower_base + up * ground;
        const float h = a::tower_height_m;
        const vec3 coreSize{s::tower_core.x, h, s::tower_core.z};
        walls.box(base + up * (s::tower_base.y * .5f), s::tower_base, a::sage);
        walls.box(base + up * (h * .5f), coreSize, a::white);
        for (float sign : {-1.f, 1.f}) {
            steel.box(base + up * (h * .5f) + east * (coreSize.x * sign * .5f),
                      {s::fascia_m, h, s::tower_floor_m}, a::safety);
            for (float y = s::tower_base.y + s::tower_floor_m; y < h; y += s::tower_floor_m)
                glazing.box(base + up * y + south * (coreSize.z * sign * .5f),
                            {coreSize.x, s::glass_height_m, s::tower_column_m}, a::glass);
        }
        const auto deck = base + up * h;
        const auto top = deck + up * s::tower_floor_m;
        const float tube = s::tower_column_m, radius = a::tower_span_m * .5f;
        const float cap = s::tower_cap_m, rail = s::tower_rail_m;
        const int steps = int(s::tower_steps);
        steel.rod(deck - up * s::tower_slab_m, deck, cap, cap, a::white, steps, true);
        glazing.rod(deck, top, radius - s::walk_width_m, radius, a::glass, steps);
        steel.rod(top, top + up * s::tower_slab_m, cap, cap, a::safety, steps, true);
        for (int i = 0; i < steps; ++i) {
            const vec3 d = horizontal(circle(turn * float(i) / s::tower_steps));
            const vec3 n = horizontal(circle(turn * float(i + 1) / s::tower_steps));
            steel.rod(deck + d * (radius - s::walk_width_m), top + d * radius, tube, tube, a::white, 5);
            const vec3 hand = deck + up * s::tower_railing_m;
            steel.rod(deck + d * cap, hand + d * cap, rail, rail, a::rail, 4);
            steel.rod(hand + d * cap, hand + n * cap, rail, rail, a::rail, 4);
        }
        const float step = s::tower_antenna_m / s::radio_levels;
        for (int j = 0; j < int(s::radio_levels); ++j) {
            const vec3 low = top + up * (step * float(j));
            steel.rod(low, low + up * step, tube, tube, j % 2 == 0 ? a::white : a::safety, 6);
        }
        const auto apex = top + up * s::tower_antenna_m;
        lights.rod(apex, apex + up * s::fascia_m, tube, tube, a::safety, 8, true);
        for (float sign : {-1.f, 1.f})
            steel.rod(top + east * (sign * radius), apex - up * step, s::tower_radio_m, s::tower_radio_m, a::rail, 4);
    }

    void tank() {
        const vec3 foot = s::tank_position + up * ground;
        const vec3 base = foot + up * (s::tank_height_m - s::tank_radius_m * 2);
        const float r = s::tank_radius_m;
        const int sides = int(s::tank_rings);
        const auto band = [&](float low, float high, float r0, float r1, vec3 color) {
            steel.rod(base + up * (r * low), base + up * (r * high), r * r0, r * r1, color, sides, true);
        };
        band(0, .43f, .36f, 1, s::tank_fill);
        band(.43f, .65f, 1, 1, a::white);
        band(.65f, 1.55f, 1, 1, s::tank_fill);
        band(1.55f, 1.68f, 1, 1, a::safety);
        band(1.68f, 2, 1, .25f, a::white);
        const float span = s::tank_leg_width_m, brace = s::tank_brace_m;
        const auto joint = base + up * (.43f * r);
        const float dz = (joint.y - foot.y) / s::tank_bays;
        for (int i = 0; i < int(s::tank_supports); ++i) {
            const vec3 at = horizontal(circle(turn * float(i) / s::tank_supports)) * (r - span);
            const vec3 next = horizontal(circle(turn * float(i + 1) / s::tank_supports)) * (r - span);
            steel.rod(foot + at, joint + at, span, span, a::white, 6);
            for (int j = 0; j < int(s::tank_bays); ++j) {
                const vec3 ring = foot + up * (float(j) * dz);
                steel.rod(ring + at, ring + up * dz + next, brace, brace, a::rail, 4);
                steel.rod(ring + next, ring + up * dz + at, brace, brace, a::rail, 4);
                steel.rod(ring + up * dz + at, ring + up * dz + next, brace, brace, a::white, 4);
            }
        }
    }

    void barracks() {
        const auto size = a::barracks_size;
        const float halfX = size.x * .5f, halfZ = size.z * .5f;
        const float gap = size.x / s::barrack_windows;
        for (int i = 0; i < int(a::barracks_count); ++i) {
            const vec3 at = a::barracks_base + up * ground + south * (float(i) * a::barracks_pitch_m);
            const auto ridge = at + up * (size.y + s::barrack_roof_m);
            walls.box(at + up * size.y * .5f, size, a::white);
            for (float sign : {-1.f, 1.f}) {
                const auto eave = at + up * size.y + south * sign * (halfZ + s::gutter_m);
                const auto side = sign * (halfX + s::gutter_m) * east;
                steel.quad(eave - side, eave + side, ridge + side, ridge - side, a::roof);
                for (int j = 0; j < int(s::barrack_windows); ++j) {
                    const float x = (float(j) + .5f) * gap - halfX;
                    const auto win = at + east * x + south * sign * halfZ + up * (size.y * .5f);
                    glazing.box(win, {s::barrack_glass_m, s::glass_height_m, s::window_margin_m}, a::glass);
                }
            }
            walls.box(at + east * halfX + up * size.y * .5f, {s::fascia_m, size.y, gap}, a::safety);
        }
    }

    void receiver() {
        const auto at = c::dish + up*ground;
        const auto joint = at + up*c::dish_height_m;
        const auto axis = glm::normalize(c::dish_lean);
        const auto u = glm::normalize(glm::cross(up,axis)), v = glm::cross(axis,u);
        const auto rim = [&](int i, float t) {
            const auto point = circle(turn*float(i%int(c::dish_sides))/c::dish_sides);
            return joint + (u*point.x + v*point.y)*(t*c::dish_radius_m) + axis*(t*t*c::dish_depth_m);
        };
        steel.rod(at,joint,c::collar_m,c::feed_radius_m,a::rail,10);
        steel.rod(joint-axis*c::collar_m,joint,c::feed_radius_m,c::collar_m,a::safety,12,true);
        const auto feed = joint + axis*c::feed_m;
        steel.rod(feed,feed+axis*c::feed_radius_m,c::feed_radius_m,c::feed_radius_m,a::safety,10,true);
        for (int i = 0; i < int(c::dish_sides); ++i) {
            const auto color = i%2 ? a::white : a::paint;
            const auto next = i+1;
            for (int j = 0; j < int(c::dish_rings); ++j) {
                const auto low = float(j)/c::dish_rings, high = float(j+1)/c::dish_rings;
                const auto p = rim(i,low), q = rim(i,high), r = rim(next,high), k = rim(next,low);
                if (j == 0) {
                    const auto first = steel.next();
                    for (auto corner : {p,q,r})
                        steel.mesh.vertices.push_back({corner,axis,{}, {u,1}, {color,1}});
                    steel.face(first, first+1, first+2);
                    continue;
                }
                steel.quad(p,q,r,k,color);
                steel.quad(k,r,q,p,a::sage);
            }
            const auto tip = rim(i,1);
            steel.rod(joint-axis*c::collar_m,tip,c::strut_m,c::strut_m,a::rail,4);
            steel.rod(tip,rim(next,1),c::strut_m,c::strut_m,a::white,4);
            if (i % int(c::dish_sides/c::struts) == 0)
                steel.rod(tip,feed,c::strut_m,c::strut_m,a::rail,4);
        }
    }

    void radio() {
        const vec3 pole = yard::mast + ground * up;
        const auto shape = [&](int i, int j) {
            const auto radial = horizontal(circle(turn * float(i) / yard::mast_poles));
            const float t = float(j) / yard::mast_lifts;
            const float radius = yard::mast_radius_m * std::lerp(1.f, yard::mast_taper, t);
            return pole + up * (t * yard::mast_height_m) + radial * radius;
        };
        const float bar = yard::bar_m;
        for (int j = 0; j < int(yard::mast_lifts); ++j) {
            const vec3 color = j % 2 ? a::white : a::safety;
            for (int i = 0; i < int(yard::mast_poles); ++i) {
                const vec3 low = shape(i, j), high = shape(i, j+1);
                steel.rod(low, high, bar, bar, color, 5);
                steel.rod(low, shape(i+1, j+1), .5f*bar, .5f*bar, color, 4);
                steel.rod(high, shape(i+1, j+1), .5f*bar, .5f*bar, color, 4);
            }
        }
        const vec3 tip = pole + up * yard::mast_height_m;
        lights.box(tip, vec3(s::fascia_m), a::safety);
        const vec3 size = yard::supply_size;
        const vec3 center = yard::supply + up * ground;
        walls.box(center + up * size.y * .5f, size, a::sage);
        steel.box(center + up * size.y, size * vec3(1,0,1) + vec3(2,1,2) * s::gutter_m, a::white);
        for (float sign : {-1.f, 1.f}) {
            const vec3 door = center + south * size.z * .5f + sign * east * size.x * .27f;
            walls.box(door + up * size.y * .4f, {size.x * .3f, size.y * .8f, s::fascia_m}, a::safety);
            glazing.box(door + up * size.y * .54f, {size.x * .265f, s::glass_height_m, s::gutter_m}, a::glass);
        }
    }

    void depot() {
        const auto side = int(yard::fuel_sides);
        for (int i = 0; i < int(yard::fuel_bases); ++i) {
            const float dz = (float(i) - .5f * (yard::fuel_bases - 1.f)) * yard::fuel_spacing_m;
            const vec3 base = yard::fuel + up * ground + south * dz;
            const float h = yard::fuel_height_m, r = yard::fuel_radius_m;
            steel.rod(base, base + up * h, r, r, a::white, side);
            steel.rod(base + up * h, base + up * (h + s::fascia_m), r, r, a::safety, side, true);
            steel.rod(base + up * h, base + up * (h + s::gutter_m), r, r * .34f, a::roof, side, true);
            steel.rod(base - east * (r + s::fascia_m), base - east * (r + s::fascia_m) + up * h,
                      s::rib_width_m, s::rib_width_m, a::rail, 6);
            steel.rod(base + up * h - east * (r + s::fascia_m), base + up * h - east * r,
                      s::rib_width_m, s::rib_width_m, a::rail, 6);
        }
        const float z = yard::fuel.z;
        const float reach = yard::fuel_bases * yard::fuel_spacing_m * .5f;
        const float x = yard::fuel.x - yard::fuel_radius_m - s::fascia_m;
        steel.rod({x, ground + s::fascia_m, z-reach}, {x, ground + s::fascia_m, z+reach},
                  s::rib_width_m, s::rib_width_m, a::rail, 6);
    }

    void tractor(vec3 at, vec3 body) {
        const auto size = yard::tractor_size;
        const float r = yard::tractor_hub_m;
        const auto base = at + up * (ground + r);
        walls.box(base + up * (size.y * .5f), size, body);
        glazing.box(base + up * (size.y * 1.42f) - east * (size.x * .21f), size * vec3(.43f,.87f,.86f), a::glass);
        steel.box(base + up * (size.y * 1.87f) - east * (size.x * .21f), size * vec3(.5f,.12f,.96f), a::white);
        for (float sign : {-1.f,1.f}) {
            for (float side : {-1.f,1.f}) {
                const vec3 p0 = base + south * (side * size.z * .5f) + east * (sign * size.x * .31f);
                const vec3 p1 = p0 + south * (side * yard::wheel_thickness_m);
                steel.rod(p0, p1, r, r, a::rubber, 8, true);
                steel.rod(p1, p1 + south * (side * s::tower_rail_m), r * .42f, r * .42f, a::white, 7, true);
            }
        }
    }

    void apron() {
        const auto cargo = yard::cargo_size;
        const vec3 origin = a::apron + east * (a::apron_size.x * .28f) - south * (a::apron_size.z * .25f);
        for (int i = 0; i < int(yard::cargo_cols); ++i) {
            for (int j = 0; j < int(yard::cargo_rows); ++j) {
                const auto offset = east * ((cargo.x + yard::cargo_gap_m) * float(i)) +
                                    south * ((cargo.z + yard::cargo_gap_m) * float(j));
                const auto center = origin + offset + up * (ground + cargo.y * .5f);
                const auto color = i % 3 == 0 ? a::sage : (i + j) % 2 ? a::safety : a::ochre;
                walls.box(center, cargo, color);
                steel.box(center + up * (cargo.y * .5f), cargo * vec3(1,.07f,1), a::white);
            }
        }
        for (int i = 0; i < int(a::hangar_count); ++i) {
            const auto at = a::hangar_base + south * (float(i) * a::hangar_pitch_m);
            const auto cart = at - east * (a::hangar_size.x * .72f) - south * (a::hangar_size.z * .43f);
            tractor(cart, a::ochre);
            for (int j = 0; j < int(yard::eave_shafts); ++j) {
                const float dx = (float(j) - yard::eave_shafts * .5f) * yard::aircon_pitch_m;
                const auto hvac = at + east * dx + up * (ground + a::hangar_size.y + s::roof_arc_m);
                walls.box(hvac + up * (yard::roof_box_m.y * .5f), yard::roof_box_m, a::white);
                steel.box(hvac + up * yard::roof_box_m.y, yard::roof_box_m * vec3(.84f,.14f,.78f), a::rail);
            }
            const auto lamp = at + south * (a::hangar_size.z * .73f) - east * (a::hangar_size.x * .48f) + up * ground;
            const auto top = lamp + up * yard::marker_tall_m;
            steel.rod(lamp, top, yard::marker_radius_m, s::tower_radio_m, a::rail, 6);
            steel.box(top, {s::fascia_m, s::gutter_m, s::walk_width_m * 2}, a::rail);
            lights.box(top - east * s::fascia_m, {s::rib_width_m, s::walk_width_m, s::walk_width_m * 2}, a::white);
        }
        tractor(a::tower_base + south * yard::pad_tower.z * .41f, a::safety);
    }

    void sleeve() {
        const vec3 foot = s::sleeve_origin + up * ground;
        const vec3 high = foot + up * s::pole_height_m;
        steel.rod(foot, high, s::pole_radius_m, s::pole_radius_m, a::rail, 8);
        const auto seam = [&](float t) {
            return high + s::sleeve_wind * (s::sleeve_length_m * t) - up * (s::sleeve_drop_m * t * t);
        };
        const auto radius = [](float t) { return std::lerp(1.f, s::sleeve_end, t) * s::sleeve_radius_m; };
        for (int j = 0; j < int(s::sleeve_sections); ++j) {
            const float lo = float(j) / s::sleeve_sections, hi = float(j + 1) / s::sleeve_sections;
            cloth.rod(seam(lo), seam(hi), radius(lo), radius(hi), j % 2 ? a::paint : a::safety, int(s::sleeve_sides));
        }
    }

    Scene finish() {
        MeshBuilder builder;
        const auto grain = sheet(builder);
        panels.submit(builder, {.name = "Pressed roof", .roughness = c::sheet_roughness,
                                 .metallic = c::metallic}, grain);
        walls.submit(builder, {.name = "Hangar siding", .roughness = a::roughness, .normalScale = surface::soil_strength}, grain);
        steel.submit(builder, {.name = "Galvanized steel", .roughness = s::metal_roughness,
                                .metallic = s::metal_metallic, .coat = s::steel_coat});
        glazing.submit(builder, {.name = "Observation glass", .roughness = s::glass_roughness,
                                  .metallic = s::glass_metallic, .coat = s::glass_coat});
        lights.submit(builder, {.name = "Tower lamp", .emissive = a::light});
        cloth.submit(builder, {.name = "Windsock", .roughness = a::roughness, .doubleSided = true});
        return builder.finish();
    }
};

struct Grove {
    Random random{std::uint32_t(a::seed)};
    Batch trunks, leaves, reeds;

    void palm(vec3 base) {
        const float height = random.range(p::palm_min_m, p::palm_max_m);
        const float radius = p::palm_radius_m * height / p::palm_max_m;
        const vec3 bend = horizontal(circle(random.unit() * turn)) * height * p::palm_sway;
        auto trunk = [&](float t) { return base + up * (height * t) + bend * (t * (1.f - .5f * t)); };
        for (int i = 0; i < int(p::palm_segments); ++i) {
            const float t = float(i) / p::palm_segments, u = float(i + 1) / p::palm_segments;
            trunks.rod(trunk(t), trunk(u), radius * (2.f - t), radius * (2.f - u),
                       a::bark * random.range(.7f, 1.3f), int(p::palm_sides));
        }
        const auto crown = trunk(1);
        const float phase = random.unit() * turn;
        for (int i = 0; i < int(p::frond_count); ++i) {
            const float angle = phase + turn * (float(i) + random.range(-.3f, .3f)) / p::frond_count;
            const vec3 branch = horizontal(circle(angle));
            const vec3 span = glm::cross(up, branch) * p::frond_width_m;
            const float length = p::frond_radius_m * random.range(.65f, 1.3f);
            const float drop = random.range(.6f, 1.4f);
            const vec3 color = glm::mix(a::shade, a::grass, random.unit());
            const auto blade = [&](float t) { return crown + length * t * (branch + up * (.88f - drop * t)); };
            const auto width = [&](float t) { return span * (.11f + std::sin(turn * .5f * t)); };
            for (int j = 0; j < int(p::frond_steps); ++j) {
                const float t = float(j) / p::frond_steps, u = float(j + 1) / p::frond_steps;
                leaves.quad(blade(t) - width(t), blade(u) - width(u), blade(u) + width(u),
                            blade(t) + width(t), color * (1.f + t * .3f));
            }
        }
    }

    void scrub(vec3 base) {
        const float radius = random.range(p::broad_min_m, p::broad_max_m);
        const float h = radius * p::broad_height;
        const vec3 color = glm::mix(a::shade, a::leaves, random.unit());
        const float phase = random.unit() * turn;
        const vec3 offset = horizontal(circle(phase)) * (.2f * radius);
        const vec3 top = base + up * h + offset;
        const unsigned sides = unsigned(p::broad_sides);
        const auto first = leaves.next();
        // A continuous, asymmetrical crown. Its upper foliage is lighter than
        // the sheltered base. Share each vertex between neighboring facets.
        for (unsigned j = 0; j < sides; ++j) {
            const auto angle = phase + turn * (float(j) + random.range(-.22f, .22f)) / p::broad_sides;
            const auto radial = horizontal(circle(angle));
            const auto spread = radius * random.range(.71f, 1.16f);
            const vec4 tangent{glm::cross(up, radial), 1};
            const auto edge = top + radial * spread + up * h * random.range(-.24f, .27f);
            const auto cap = top + radial * spread * .49f + up * h * random.range(.52f, .92f);
            const auto upper = glm::mix(color, a::grass, random.unit() * .42f);
            leaves.mesh.vertices.push_back({base + radial * spread * .73f - up * h * .15f, radial,
                                             {}, tangent, {color * .68f, 1}});
            leaves.mesh.vertices.push_back({edge, glm::normalize(radial + up * .32f), {}, tangent, {color, 1}});
            leaves.mesh.vertices.push_back({cap, glm::normalize(radial + up), {}, tangent, {upper, 1}});
            const auto l = first + j*3, r = first + ((j + 1)%sides)*3;
            for (unsigned level : {0u,1u}) {
                leaves.face(l+level, l+level+1, r+level);
                leaves.face(r+level, l+level+1, r+level+1);
            }
            leaves.face(l+2, first + sides*3, r+2);
        }
        leaves.mesh.vertices.push_back({top + up * h, up, {}, {1,0,0,1}, {glm::mix(color, a::grass, .4f), 1}});
    }

    void reed(vec3 base) {
        const float height = p::reed_height_m * random.range(.4f, 1.f);
        const vec3 tint = glm::mix(a::leaves, a::straw, random.unit());
        const float phase = random.unit() * turn;
        for (int i = 0; i < int(p::reed_fans); ++i) {
            const vec3 d = horizontal(circle(phase + turn * float(i) / p::reed_fans));
            const vec3 foot = base + d * p::reed_width_m;
            const vec3 tip = foot + d * p::reed_spread_m + up * height;
            const vec3 w = glm::cross(d, up) * p::reed_width_m;
            reeds.quad(foot - w, foot + w, tip + w * .08f, tip - w * .08f, tint);
        }
    }

    vec3 plant(float low, float high) {
        // Reject the equipment yard, the clear approach sector and all paved areas.
        for (;;) {
            const float r = random.range(low, high);
            const vec2 spot = loofah::shore(random.unit() * turn) * r;
            if (std::abs(spot.x) < p::line_west_m + yard::cluster_spread_m) continue;
            if (std::abs(spot.y) < a::taxi_half_m + yard::outer_shore_m && std::abs(spot.x) < a::apron.x + a::apron_size.x) continue;
            return horizontal(spot, world::height(spot.x, spot.y));
        }
    }

    Scene finish() {
        for (int i = 0; i < int(a::palm_count); ++i) {
            if (i < int(p::inner_reserve)) {
                const auto line = float(i) - p::inner_reserve * .5f;
                palm({-p::line_west_m, ground, p::line_pitch_m * line});
            } else {
                palm(plant(p::clear_radius, p::plant_limit));
            }
        }
        // Break up the silhouette with overlapping groups where soil is moist.
        for (int i = 0; i < int(a::scrub_count);) {
            vec3 grove;
            int trials = 0;
            do {
                grove = plant(p::clear_radius, p::plant_limit);
                ++trials;
            } while (grass::moisture(xz(grove)) > loofah_cover::islands && trials < int(yard::cluster_max));
            const int amount = int(random.range(yard::cluster_min, yard::cluster_max));
            for (int j = 0; j < amount; ++j, ++i) {
                const float angle = random.unit() * turn;
                const float d = std::sqrt(random.unit()) * yard::cluster_spread_m;
                const auto at = xz(grove) + circle(angle) * d;
                if (loofah::radius(at.x, at.y) > a::sand) continue;
                scrub(horizontal(at, world::height(at.x, at.y)));
            }
        }
        for (int i = 0; i < int(yard::tree_count); ++i) {
            const vec3 at = yard::tree_line + south * (yard::tree_pitch_m * float(i));
            palm(at + up * ground);
            palm(at - east * yard::tree_pitch_m + up * ground);
        }
        for (int i = 0; i < int(p::shore_reeds); ++i) reed(plant(a::sand - a::shore_width, a::sand));
        for (int i = 0; i < int(p::inland_reeds); ++i) {
            const float z = random.range(-a::taxi_half_m, a::taxi_half_m);
            if (std::abs(std::remainder(z, a::taxi_spacing_m)) < a::taxi_width_m) continue;
            const float side = i % 2 ? 1.f : -1.f;
            const float x = random.range(runway::width_m * .5f + p::clearance_m, a::taxi_east_m - a::taxi_width_m);
            reed({x * side, ground, z});
        }
        MeshBuilder builder;
        trunks.submit(builder, {.name = "Palm bark"});
        leaves.submit(builder, {.name = "Coastal hammock", .doubleSided = true});
        reeds.submit(builder, {.name = "Marsh sedge", .doubleSided = true});
        return builder.finish();
    }
};
} // namespace

Scene buildings() {
    Yard yard;
    yard.walls.repeat = s::roof_tile_m;
    yard.panels.repeat = c::sheet_m;
    for (int i = 0; i < int(a::hangar_count); ++i)
        yard.hangar(a::hangar_base + up * ground + south * (float(i) * a::hangar_pitch_m), i);
    yard.radio();
    yard.receiver();
    yard.depot();
    yard.apron();
    yard.lookout();
    yard.tank();
    yard.barracks();
    yard.sleeve();
    return yard.finish();
}

Scene vegetation() { return Grove{}.finish(); }
} // namespace world::detail
