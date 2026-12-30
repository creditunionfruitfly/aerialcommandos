#include "detail.hpp"
#include "airfield.hpp"
#include "geo.hpp"
#include "loofah_service.hpp"
#include "runway.hpp"
#include "structures.hpp"
#include "sheet.hpp"
#include "field_finish.hpp"
#include "cladding_map.hpp"
#include "roofwork.hpp"

namespace world::detail {
namespace {
namespace a = airfield;
namespace c = cladding;
namespace s = structures;
namespace yard = loofah_service;
namespace h = citrus_yard;
constexpr float ground = runway::center.y - a::apron_drop_m;
constexpr vec3 east{1, 0, 0}, south{0, 0, 1};

struct Yard {
    Layered walls, glazing, cloth, lights, panels;
    std::array<Layered,4> fittings;
    Layered& metal(vec3 p) {
        return fittings[(p.x>0 ? 1u : 0u)+(p.z>0 ? 2u : 0u)];
    }

    void hangar(vec3 origin, int index) {
        auto& steel=metal(origin);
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
            field::shutter(panels,steel,glazing,sill,bay,high,i,tint);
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
        for (float sign : {-1.f,1.f})
            field::service(steel,glazing,front+south*(sign*(depth-s::hangar_end_m*.5f)),-1);
        const float rail = high + s::glass_height_m;
        const auto braceEnd = front - east*s::gutter_m;
        steel.box(braceEnd + up*rail, {lip, lip, size.z},a::white);
        steel.box(braceEnd + up*(rail+c::rail_height_m), {lip, lip, size.z},a::rail);
        const auto braces=steel.mark();
        const float count = s::hangar_doors*c::truss_steps;
        for (int i = 0; i < int(count); ++i) {
            const auto low = braceEnd + south*(size.z * (float(i)/count-.5f));
            const auto next = low + south * (size.z/count);
            const auto begin = low + up*(rail+(i%2 ? 0.f : c::rail_height_m));
            const auto end = next + up*(rail+(i%2 ? c::rail_height_m : 0.f));
            steel.rod(begin,end,c::strut_m,c::strut_m,a::rail,4);
        }
        steel.omitDistant(braces,c::rail_height_m*.5f);
        for (float sign : {-1.f,1.f}) {
            for (int i = 0; i < int(c::bollard_count); ++i) {
                const auto foot = front + south*(sign*(depth - s::hangar_end_m))
                                  - east*(s::gutter_m + float(i)*c::bollard_gap_m);
                const float r = c::bollard_radius_m;
                const auto head = foot + up*c::bollard_m;
                steel.spindle(foot,head,r,r,a::ochre,6,true);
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
        auto& steel=metal(a::tower_base);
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
            const auto lip=steel.mark();
            const auto level=top+up*s::tower_slab_m;
            steel.rod(level+d*cap,level+n*cap,rail,rail,a::white,5);
            const auto shade=top-up*h::trim_m;
            steel.rod(shade+d*radius,shade+n*radius,h::cap_m,h::cap_m,h::deck_tint,5);
            const auto mid=hand-up*(s::tower_railing_m*.5f);
            steel.rod(mid+d*cap,mid+n*cap,rail,rail,a::white,4);
            steel.omitDistant(lip,s::tower_railing_m);
        }
        const float step = s::tower_antenna_m / s::radio_levels;
        for (int j = 0; j < int(s::radio_levels); ++j) {
            const vec3 low = top + up * (step * float(j));
            steel.rod(low, low + up * step, tube, tube, j % 2 == 0 ? a::white : a::safety, 6);
        }
        const auto roof=top+up*s::tower_slab_m;
        steel.spindle(roof,roof+up*h::radio_stem_m,h::radio_ring_m,h::radio_ring_m,a::white,12,true);
        for (float sign : {-1.f,1.f}) {
            const auto mast=roof+south*(sign*radius);
            steel.spindle(mast,mast+up*h::radio_stem_m,h::radio_radius_m,h::fastener_m,a::rail,8,true);
        }
        const auto apex = top + up * s::tower_antenna_m;
        lights.rod(apex, apex + up * s::fascia_m, tube, tube, a::safety, 8, true);
        for (float sign : {-1.f, 1.f})
            steel.rod(top + east * (sign * radius), apex - up * step, s::tower_radio_m, s::tower_radio_m, a::rail, 4);
    }

    void tank() {
        auto& steel=metal(s::tank_position);
        const vec3 foot = s::tank_position + up * ground;
        const vec3 base = foot + up * (s::tank_height_m - s::tank_radius_m * 2);
        const float r = s::tank_radius_m;
        const int sides = int(s::tank_rings);
        const auto band = [&](float low, float high, float r0, float r1, vec3 color) {
            steel.spindle(base + up * (r * low), base + up * (r * high), r * r0, r * r1, color, sides, true);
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
            steel.spindle(foot + at, joint + at, span, span, a::white, 6);
            for (int j = 0; j < int(s::tank_bays); ++j) {
                const vec3 ring = foot + up * (float(j) * dz);
                steel.rod(ring + at, ring + up * dz + next, brace, brace, a::rail, 4);
                steel.rod(ring + next, ring + up * dz + at, brace, brace, a::rail, 4);
                steel.rod(ring + up * dz + at, ring + up * dz + next, brace, brace, a::white, 4);
            }
        }
    }

    void barracks() {
        auto& steel=metal(a::barracks_base);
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
                panels.quad(eave - side, eave + side, ridge + side, ridge - side, a::roof);
                const auto end=at+east*(sign*halfX);
                field::gable(walls,steel,end+up*size.y,sign,halfZ+s::gutter_m);
                field::service(steel,glazing,sign>0?end+east*(s::fascia_m*.5f):end,sign);
                steel.rod(eave-side,eave+side,h::cap_m,h::cap_m,a::white,6);
                for (int j = 0; j < int(s::barrack_windows); ++j) {
                    const float x = (float(j) + .5f) * gap - halfX;
                    const auto win = at + east * x + south * sign * halfZ + up * (size.y * .5f);
                    glazing.box(win, {s::barrack_glass_m, s::glass_height_m, s::window_margin_m}, a::glass*h::optic_gain);
                    field::window(steel,win,sign);
                }
            }
            walls.box(at + east * halfX + up * size.y * .5f, {s::fascia_m, size.y, gap}, a::safety);
        }
    }

    void receiver() {
        auto& steel=metal(c::dish);
        const auto at = c::dish + up*ground;
        const auto joint = at + up*c::dish_height_m;
        const auto axis = glm::normalize(c::dish_lean);
        const auto u = glm::normalize(glm::cross(up,axis)), v = glm::cross(axis,u);
        const auto rim = [&](int i, float t) {
            const auto point = circle(turn*float(i%int(c::dish_sides))/c::dish_sides);
            return joint + (u*point.x + v*point.y)*(t*c::dish_radius_m) + axis*(t*t*c::dish_depth_m);
        };
        steel.spindle(at,joint,c::collar_m,c::feed_radius_m,a::rail,10);
        steel.rod(joint-axis*c::collar_m,joint,c::feed_radius_m,c::collar_m,a::safety,12,true);
        const auto feed = joint + axis*c::feed_m;
        steel.spindle(feed,feed+axis*c::feed_radius_m,c::feed_radius_m,c::feed_radius_m,a::safety,10,true);
        for (int i = 0; i < int(c::dish_sides); ++i) {
            const auto color = i%2 ? a::white : a::paint;
            const auto next = i+1;
            for (int j = 0; j < int(c::dish_rings); ++j) {
                const auto low = float(j)/c::dish_rings, high = float(j+1)/c::dish_rings;
                const auto p = rim(i,low), q = rim(i,high), r = rim(next,high), k = rim(next,low);
                if (j == 0) {
                    const auto first = steel.next();
                    for (auto corner : {p,q,r}) {
                        const auto uv=vec2(glm::dot(corner-joint,u),glm::dot(corner-joint,v))/steel.repeat;
                        steel.mesh.vertices.push_back({corner,axis,uv,{u,1},{color,1}});
                    }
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
        auto& steel=metal(yard::mast);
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
        auto& steel=metal(yard::fuel);
        const auto side = int(yard::fuel_sides);
        for (int i = 0; i < int(yard::fuel_bases); ++i) {
            const float dz = (float(i) - .5f * (yard::fuel_bases - 1.f)) * yard::fuel_spacing_m;
            const vec3 base = yard::fuel + up * ground + south * dz;
            const float h = yard::fuel_height_m, r = yard::fuel_radius_m;
            steel.spindle(base, base + up * h, r, r, a::white, side);
            steel.spindle(base + up * h, base + up * (h + s::fascia_m), r, r, a::safety, side, true);
            steel.spindle(base + up * (h+s::fascia_m), base + up * (h + s::gutter_m), r, r * .34f, a::roof, side, true);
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
        auto& steel=metal(at);
        const auto size = yard::tractor_size;
        const float r = yard::tractor_hub_m;
        const auto base = at + up * (ground + r);
        steel.box(base + up * (size.y * .5f), size, body);
        const auto cabin=base+size*h::cab_offset;
        const auto frame=size*h::cab_size;
        glazing.box(cabin,frame,a::glass);
        steel.box(base+size*vec3(h::cab_offset.x,h::canopy_rise,0),size*h::canopy_size,a::white);
        for (float sign : {-1.f,1.f}) {
            const auto end=base+east*(sign*size.x*.5f);
            const auto bumper=end+east*(sign*h::bumper_m*.5f);
            steel.box(bumper,{h::bumper_m,h::bumper_m,size.z*h::bumper_extension},a::rail);
            const auto trim=steel.mark();
            const auto grille=end+up*h::hood_rise_m;
            steel.box(grille,h::grill_m,a::rubber);
            for (int k=0;k<int(h::grill_bars);++k) {
                const auto offset=float(k)-.5f*(h::grill_bars-1.f);
                const auto barCenter=grille+east*(sign*h::grill_m.x*.5f)+up*(offset*h::grill_spacing_m);
                steel.box(barCenter,{h::fastener_m,h::fastener_m,h::grill_m.z},a::rail);
            }
            for (float side : {-1.f,1.f}) {
                const auto corner=cabin+frame*vec3(sign,0,side)*.5f;
                steel.box(corner,{h::guard_m,frame.y,h::guard_m},body);
                const auto light=grille+south*(side*h::headlight_spacing_m);
                steel.box(light,{h::guard_m,h::lamp_width_m,h::lamp_width_m},sign>0 ? a::white : a::safety);
            }
            steel.closeOnly(trim,h::guard_m);
            for (float side : {-1.f,1.f}) {
                const vec3 p0 = base + south * (side * size.z * .5f) + east * (sign * size.x * .31f);
                const vec3 p1 = p0 + south * (side * yard::wheel_thickness_m);
                steel.spindle(p0, p1, r, r, a::rubber, 8, true);
                steel.rod(p1, p1 + south * (side * s::tower_rail_m), r * .42f, r * .42f, a::white, 7, true);
                const auto axle=steel.mark();
                const auto wheel=p0+up*(r+h::guard_m)+south*(side*yard::wheel_thickness_m*.5f);
                steel.box(wheel,{r*2.f+h::guard_m,h::guard_m,yard::wheel_thickness_m+h::guard_m},body);
                const auto door=base+south*(side*size.z*.5f);
                steel.box(door,{r*2.f,h::guard_m,h::nose_m},a::rail);
                steel.closeOnly(axle,yard::wheel_thickness_m+h::guard_m);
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
                auto& steel=metal(center);
                steel.box(center + up * (cargo.y * .5f), cargo * vec3(1,.07f,1), a::white);
            }
        }
        for (int i = 0; i < int(a::hangar_count); ++i) {
            const auto at = a::hangar_base + south * (float(i) * a::hangar_pitch_m);
            auto& steel=metal(at);
            const auto cart = at - east * (a::hangar_size.x * .72f) - south * (a::hangar_size.z * .43f);
            tractor(cart, a::ochre);
            for (int j = 0; j < int(yard::eave_shafts); ++j) {
                const float dx = (float(j) - yard::eave_shafts * .5f) * yard::aircon_pitch_m;
                const auto hvac = at + east * dx + up * (ground + a::hangar_size.y + s::roof_arc_m);
                walls.box(hvac + up * (yard::roof_box_m.y * .5f), yard::roof_box_m, a::white);
                const auto cover=yard::roof_box_m*h::vent_lid;
                steel.box(hvac + up * yard::roof_box_m.y, cover, a::rail);
                const auto lid=hvac+up*(yard::roof_box_m.y+cover.y*.5f+district::sunshade_m);
                for (float sign : {-1.f,1.f}) roofwork::rotor(steel,lid+south*(sign*h::fan_m));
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
        auto& steel=metal(s::sleeve_origin);
        const vec3 foot = s::sleeve_origin + up * ground;
        const vec3 high = foot + up * s::pole_height_m;
        steel.spindle(foot,high,s::pole_radius_m,s::pole_radius_m,a::rail,8);
        field::windsock(cloth,high);
    }

    Scene finish() {
        Levels builder;
        const auto cladding=sheet(builder.mesh);
        const auto glass=field::glass(builder.mesh);
        builder.add(panels,{.name="Pressed roof",.roughness=c::sheet_roughness,.metallic=c::metallic},cladding);
        builder.add(walls,{.name="Hangar siding",.roughness=a::roughness,.normalScale=surface::soil_strength},cladding);
        const auto metal=builder.mesh.material({.name="Galvanized steel",.roughness=s::metal_roughness,
                                     .metallic=s::metal_metallic,.coat=s::steel_coat},rolled(builder.mesh));
        for (auto& part : fittings) builder.add(part,metal);
        builder.add(glazing,{.name="Observation glass",.roughness=s::glass_roughness,
                             .metallic=s::glass_metallic,.coat=s::glass_coat},glass);
        builder.add(lights,{.name="Tower lamp",.emissive=a::light},glass);
        builder.add(cloth,{.name="Windsock",.roughness=a::roughness,.doubleSided=true},field::cloth(builder.mesh));
        return builder.finish();
    }
};

} // namespace

Scene buildings() {
    Yard yard;
    yard.walls.repeat = s::roof_tile_m;
    for (auto& part : yard.fittings) part.repeat=alloy::metres;
    yard.glazing.repeat=yard.lights.repeat=h::glass_m;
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

} // namespace world::detail
