#include "boardwalk.hpp"
#include "bayside.hpp"
#include "bath_finish.hpp"
#include "cladding_map.hpp"
#include "deck_finish.hpp"
#include "stay_skin.hpp"
#include "bridge_details.hpp"
#include "bridge_colors.hpp"

namespace world::detail {
namespace {
namespace b = bridge_layout;
namespace d = bridge_details;
namespace c = bridge_colors;
namespace g = girder;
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

Section parapet(const tampa::Landing& stop, float side) {
    auto rail = stop.frame;
    rail.at += side * .5f * (stop.width - fishing::kerb_m) * rail.right;
    return rail;
}

void rails(Layered& steel, std::span<const tampa::Landing> path) {
    namespace f = fishing;
    const vec2 post(f::post_m);
    for (std::size_t i = 0; i < path.size(); ++i) {
        for (const auto side : {-1.f,1.f}) {
            const auto rail = parapet(path[i],side);
            column(steel, rail, 0, rail.at.y + f::kerb_height_m, rail.at.y + f::rail_m, post, post, f::rail);
            if (i == 0) continue;
            const auto prior = parapet(path[i-1],side);
            guard(steel, prior, rail, 0, f::post_m, f::rail_m-f::top_rail_m, f::top_rail_m, f::rail);
            auto mid = rail;
            mid.at = (rail.at + prior.at) * .5f;
            const auto start=steel.mark();
            column(steel, mid, 0, mid.at.y + f::kerb_height_m, mid.at.y + f::rail_m, post, post, c::salt);
            steel.omitDistant(start,f::rail_m);
        }
    }
}

// A narrow continuation meets the measured land side of each pier.
void accessLane(Batch& road, std::span<const tampa::Landing> path) {
    namespace f = fishing;
    namespace a = tampa::approach;
    const float sign = path.front().frame.s < 0 ? -1.f : 1.f;
    const auto& foot = (sign < 0 ? path.front() : path.back()).frame;
    const float inset = glm::dot(xz(foot.at),a::side) - tampa::lateral(foot.s);
    const float end = f::access_m + f::merge_m;
    const auto get = [&](float along) {
        auto q = tampa::section(foot.s + sign*along);
        const float shift = glm::smoothstep(f::access_m,end,along);
        const float x = tampa::lateral(q.s) + std::lerp(inset,-f::curb_offset_m,shift);
        q.at = horizontal(a::position(q.s,x),causeway::crown_m+d::paint_y_m);
        return q;
    };
    const auto count = unsigned(std::ceil(end/f::bay_m));
    auto first = get(0);
    for (unsigned i=1; i<=count; ++i) {
        const auto last = get(float(i)*end/float(count));
        const auto& from = sign < 0 ? last : first;
        const auto& to = sign < 0 ? first : last;
        stripe(road, from, to, 0, f::width_m, 0, causeway::parking);
        stripe(road, from, to, -f::terminal_m, d::line_m, d::scuff_y_m, c::white);
        first = last;
    }
}

// Broad concrete lip, separate rails and stained paired piles. Both low
// approaches share the crossing's two textured batches and depth policy.
void landing(Batch& stone, Batch& road, std::span<const tampa::Landing> path) {
    namespace f = fishing;
    accessLane(road,path);
    for (std::size_t i = 0; i < path.size(); ++i) {
        const auto& stop = path[i];
        const auto& z = stop.frame;
        const auto top = z.at.y - f::slab_m;
        const auto sill = top - f::crosshead_height_m;
        const vec2 crosshead(stop.width, f::crosshead_m);
        column(stone, z, 0, sill, top, crosshead, crosshead, c::shade);
        for (float side : {-1.f,1.f}) {
            const vec2 pile(f::pile_m), collar(f::pile_m + d::collar_m);
            const auto tide = std::min(f::tide_m,sill*.5f);
            column(stone, z, stop.pile(side), tide, sill, pile, pile, c::salt);
            column(stone, z, stop.pile(side), -b::seaward_m, tide, collar, pile, c::algae);
            if (i>0) guard(stone, parapet(path[i-1],side), parapet(stop,side),
                           0, f::kerb_m, 0, f::kerb_height_m, c::warm);
        }
        const float r = stop.width*.5f;
        if (i == 0 || i+1 == path.size()) {
            const float x = i == 0 ? r : -r;
            stone.quad(z.point(-x,0),z.point(x,0),z.point(x,-f::slab_m),z.point(-x,-f::slab_m),c::warm);
            if (stop.fromBank > 0) {
                const vec2 bumper(stop.width, f::kerb_m);
                column(stone, z, 0, z.at.y, z.at.y + f::rail_m, bumper, bumper, c::warm);
            }
        }
        if (i == 0) continue;
        const auto& prev = path[i-1];
        const auto& a = prev.frame;
        const auto q = prev.width*.5f;
        const float tint = 1.f + d::shade * noise(int(z.s), int(a.s));
        road.quad(a.point(-q,0),z.point(-r,0),z.point(r,0),a.point(q,0),tint*f::deck);
        stone.quad(a.point(q,-f::slab_m),z.point(r,-f::slab_m),z.point(-r,-f::slab_m),a.point(-q,-f::slab_m),c::shade);
        stone.quad(a.point(q,0),z.point(r,0),z.point(r,-f::slab_m),a.point(q,-f::slab_m),c::warm);
        stone.quad(a.point(-q,-f::slab_m),z.point(-r,-f::slab_m),z.point(-r,0),a.point(-q,0),c::salt);
    }
}

// Split the crossing into three contiguous regions. A pass over the center
// can keep the curved haunches there and still simplify both long ramps.
using Sections=std::array<Layered,3>;
Layered& region(Sections& groups,float station) {
    return groups[std::abs(station)<g::zone_m ? 1 : (station<0 ? 0 : 2)];
}

void viaduct(Sections& sides, Batch& stone, Batch& road, const Section& a, const Section& z) {
    deck::precast(region(sides,(a.s+z.s)*.5f),a,z);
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

// Permanent narrow shore ribbons preserve both tidal openings and the
// tie-in from each low deck as the regional terrain changes resolution.
void causeways(Batch& ground) {
    namespace a = tampa::approach;
    namespace l = causeway;
    for (const auto key : a::keys) {
        const auto cut = [&](float s) {
            const auto banks = a::limits(key,s);
            const auto left = banks.x, right = banks.y;
            const auto middle = (left + right)*.5f;
            const std::array positions{left-l::shelf_m, left, left+l::wet_m, left+l::foreshore_m,
                                       left+l::open_m, std::lerp(left,middle,.65f), middle,
                                       std::lerp(right,middle,.65f), right-l::open_m,
                                       right-l::foreshore_m, right-l::wet_m, right, right+l::shelf_m};
            constexpr std::array colors{l::wash,l::wash,l::sand,l::dry,l::scrub,l::edge,l::scrub,
                                        l::edge,l::scrub,l::dry,l::sand,l::wash,l::wash};
            static_assert(colors.size()==positions.size());
            struct Spot { vec3 p, tint; };
            std::array<Spot,positions.size()> line;
            const float roadway = tampa::lateral(s);
            const auto& treeLine = tampa::shadeTrees();
            for (std::size_t k=0; k<line.size(); ++k) {
                const auto x = positions[k];
                const auto h = a::elevation(a::depth(key,s,banks,x));
                const auto point = a::position(s,x);
                auto color = colors[k];
                if (k>3 && k+4<line.size()) {
                    const float density = .5f + .5f*noise(int(s),int(x));
                    color = glm::mix(l::edge,l::scrub,density);
                    const float gravel = 1-glm::smoothstep(half,half+l::foreshore_m,std::abs(roadway-x));
                    color = glm::mix(color,l::gravel,gravel);
                    if (key.data() == tampa::traces::bank_north) {
                        const auto local = point-tampa::shadeOrigin();
                        float shade = 0;
                        for (const auto& tree : treeLine.trees) {
                            const auto to = local-xz(tree.base);
                            const auto radius = tree.radius*canopy::occlusion_spread;
                            shade = std::max(shade,1-glm::dot(to,to)/(radius*radius));
                        }
                        color *= 1 - canopy::occlusion_strength*shade;
                    }
                }
                line[k] = {horizontal(point,h),color*(1+d::shade*noise(int(s),int(k)))};
            }
            return line;
        };
        const auto begin = key.front().x, end = key.back().x;
        auto first = cut(begin-l::shelf_m);
        const auto add = [&](float s) {
            const auto last = cut(s);
            for (std::size_t k=1; k<last.size(); ++k) {
                const auto base = ground.next();
                ground.quad(first[k-1].p,last[k-1].p,last[k].p,first[k].p,first[k-1].tint);
                ground.mesh.vertices[base+1].color = {last[k-1].tint,1};
                ground.mesh.vertices[base+2].color = {last[k].tint,1};
                ground.mesh.vertices[base+3].color = {first[k].tint,1};
            }
            first = last;
        };
        for (const float rim : {0.f,l::wet_m,l::foreshore_m,l::open_m}) add(begin+rim);
        const auto sections = unsigned(std::ceil((end-begin-2*l::open_m)/l::strip_m));
        for (unsigned j=1; j<sections; ++j)
            add(std::lerp(begin+l::open_m,end-l::open_m,float(j)/float(sections)));
        for (const float rim : {l::open_m,l::foreshore_m,l::wet_m,0.f,-l::shelf_m}) add(end-rim);
    }
}

void roadFill(Batch& fill, const Section& a, const Section& z) {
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

void pier(Layered& stone, const Section& f, float offset, vec2 size) {
    const auto top = f.at.y - tampa::deckDepth(f.s);
    const auto foot = std::min(b::foot_height_m, top*.5f);
    const auto upper = std::max(top - d::pier_neck_m, std::min(d::low_y_m,(top+foot)*.5f));
    const auto first=stone.next();
    const auto radius=std::max(size.x,size.y)*.5f;
    const auto oval=[&](float low,float high,float start,float end,vec3 tint) {
        stone.spindle(up*low,up*high,radius*start,radius*end,tint,int(g::pier_sides));
    };
    const auto line=foot*g::tide;
    oval(-b::seaward_m,line,d::foot_spread,d::foot_spread,c::algae);
    oval(line,foot,d::foot_spread,1,c::salt);
    oval(foot,upper,1,d::pier_taper,c::concrete);
    oval(upper,top,d::pier_taper,1,c::warm);
    const auto scale=size/(2*radius);
    deck::place(stone,first,f.site(offset,0),{f.right*scale.x,up,f.along*scale.y});
    column(stone,f,offset,top-d::collar_m,top+d::collar_m,size,size+d::collar_m,c::shade);
}

void tower(Layered& stone, const Section& f) {
    const float top = bridge_facts::height_m;
    const vec2 base{b::mast_foot_m, b::mast_length_m}, cap{b::mast_top_m, b::mast_length_m * d::pylon_batter};
    const auto foundation = f.site(0, 0);
    stone.spindle(foundation - up*b::seaward_m, foundation + up*d::jetty_height_m,
              d::foundation_radius_m, d::foundation_radius_m, c::salt, int(d::ring_segments), true);
    stone.spindle(foundation - up*d::collar_m, foundation + up*d::collar_m,
              d::rock_ring_m, d::foundation_radius_m, c::slate, int(d::ring_segments));
    column(stone, f, 0, f.at.y, top, base, cap, c::warm);
    column(stone, f, 0, top, top + d::cap_m, cap, cap * d::crown_taper, c::white);
    for (float side : {-1.f, 1.f}) {
        const auto foot = f.point(side * base.x*.5f, b::rail_m);
        const auto head = f.site(side * cap.x*.5f, top);
        stone.spindle(foot, head, d::mast_flute_m, d::stud_radius_m, c::concrete, int(d::facets));
    }
}

void dolphins(Layered& stone, const Section& f) {
    for (float side : {-1.f, 1.f}) {
        for (int i = 0; i < int(d::fender_count); ++i) {
            const float u = float(i) - .5f * (d::fender_count - 1);
            const float lateral = side * (d::fender_distance_m - u*u*d::fender_radius_m);
            const float station = u * d::fender_step_m;
            const auto foot = f.site(lateral, -b::seaward_m, station);
            const auto top = f.site(lateral, d::jetty_height_m, station);
            stone.spindle(foot, top, d::fender_radius_m, d::fender_radius_m, c::concrete, int(d::ring_segments), true);
            stone.spindle(top - up*d::pier_sill_m, top - up*d::collar_m, d::fender_radius_m+d::groove_m,
                      d::fender_radius_m+d::groove_m, c::shade, int(d::ring_segments));
        }
    }
}

void lamp(Layered& poles, const Section& f, float side) {
    const float x = side * (half - .5f*d::curb_m);
    const auto p = f.point(x, b::rail_m), stem = p + up * d::lamp_height_m;
    const auto light = stem + up * d::lamp_tilt_m - f.right * (side*d::lamp_arm_m);
    poles.spindle(p, stem, d::lamp_radius_m, d::lamp_radius_m*d::lamp_taper, c::galvanized, int(d::facets));
    poles.spindle(stem, light, d::lamp_radius_m*d::lamp_taper,
              d::lamp_radius_m*d::lamp_taper, c::galvanized, int(d::facets));
    const auto head = vec2(d::hood_m*2.f, d::hood_m);
    const auto mount=x-side*d::lamp_arm_m;
    column(poles,f,mount,light.y-d::cap_m,light.y,head,head,c::glass);
    const auto trim=poles.mark();
    column(poles,f,mount,light.y,light.y+g::cap_m,head+g::recess_m,head,c::galvanized);
    poles.rod(stem-up*d::lamp_tilt_m,glm::mix(stem,light,d::lamp_taper),
              g::strut_m,g::strut_m,c::galvanized,4);
    poles.closeOnly(trim,d::lamp_tilt_m);
}

// Leave a visible seat at the foot of every stay. At the other end the
// emergence point depends on both mast taper and stay angle.
void socket(Layered& fittings,vec3 head,vec3 foot) {
    const auto axis=glm::normalize(head-foot);
    const auto along=glm::normalize(horizontal(xz(axis)));
    const auto across=glm::cross(up,along);
    const Section gate{0,foot-up*b::stay_height_m,across,along};
    const auto radius=d::sleeve_radius_m;
    const int facets=int(g::stay_sides);
    const auto shoulder=foot+axis*d::terminal_m;
    fittings.spindle(foot-axis*d::terminal_m,shoulder,radius,radius,c::steel,facets);
    fittings.spindle(shoulder,shoulder+axis*d::terminal_m,radius,b::stay_radius_m,c::gold,facets);

    const auto start=fittings.mark();
    const auto level=gate.at.y+b::rail_m;
    const vec2 seat(g::shield_m*2.f,d::terminal_m);
    column(fittings,gate,0,level,level+g::cap_m,seat,seat-g::recess_m,c::galvanized);
    for (float side : {-1.f,1.f}) {
        const auto x=side*(radius+g::sleeve_m);
        column(fittings,gate,x,level+g::cap_m,foot.y+g::bracket_m,
               {g::bracket_m,seat.y-g::recess_m},{g::cap_m,g::wedge_m},c::steel);
    }
    fittings.rod(foot-across*g::socket_m,foot+across*g::socket_m,
                 g::cleat_m,g::cleat_m,c::galvanized,int(d::facets),true);
    fittings.omitDistant(start,g::socket_m);

    const auto deckLevel=bridge_facts::clearance_m+b::deck_depth_m;
    const auto height=bridge_facts::height_m-deckLevel;
    const auto halfDepth=b::mast_length_m*.5f;
    const auto taper=halfDepth*(1.f-d::pylon_batter)/height;
    const auto reach=(halfDepth-taper*(head.y-deckLevel))/(glm::length(xz(axis))-axis.y*taper);
    const auto entry=head-axis*reach;
    fittings.spindle(entry+axis*g::cap_m,entry-axis*g::wedge_m,
                     radius+g::sleeve_m,radius,c::steel,facets);
    const auto fine=fittings.mark();
    fittings.rod(shoulder-axis*g::strap_m,shoulder,radius+g::sleeve_m,
                 radius+g::sleeve_m,c::galvanized,facets,true);
    fittings.rod(entry-axis*g::wedge_m,entry-axis*(g::wedge_m+g::strap_m),
                 radius,b::stay_radius_m,c::galvanized,facets);
    fittings.closeOnly(fine,g::strap_m);
}

void finish(Layered& paint, Batch& steel, const Section& a, const Section& z) {
    const auto first=paint.mark();
    for (const auto sign : {-1.f, 1.f}) {
        const auto x = sign * (half - d::curb_m);
        guard(steel, a, z, x, d::cap_m, b::rail_m, d::cap_m, c::galvanized);
        for (float wing : {-1.f, 1.f}) {
            const auto lane = sign * (d::lane_center_m + wing * d::lane_width_m*.5f);
            for (float track : {-1.f, 1.f})
                stripe(paint, a, z, lane + track*d::tire_m, d::tire_m, d::scuff_y_m, c::wear);
        }
    }
    paint.omitDistant(first,d::tire_m);
}
} // namespace

Scene bridge(unsigned* cableDraw) {
    Layered stone,road,cables,towers;
    Sections sides,supports;
    for (auto& field : supports) field.repeat=deck::repeat;
    stone.repeat=towers.repeat=deck::repeat;
    road.repeat=d::repeat_m;
    cables.repeat=g::jacket_m;
    causeways(road);
    const auto& stations = tampa::stations();
    for (std::size_t i = 1; i < stations.size(); ++i) {
        const auto& a = stations[i-1];
        const auto& z = stations[i];
        viaduct(sides, stone, road, a, z);
        if (std::abs(a.s) >= tampa::bank(a.s) && tampa::tidalCut((a.s+z.s)*.5f)>0) roadFill(road, a, z);
    }
    for (const auto& path : tampa::boardwalks()) landing(stone, road, path);
    tampa::piers([&](const Section& at, bool main, bool split) {
        auto& piers=region(supports,at.s);
        if (split) {
            for (float x : {-d::lower_offset_m, d::lower_offset_m})
                pier(piers, at, x, {d::lower_span_m, d::pier_length_m});
        } else if (main) {
            pier(piers, at, 0, {b::slab_width_m, b::slab_depth_m});
            tower(towers, at);
            dolphins(towers, at);
        } else pier(piers, at, 0, {d::pier_width_m, d::pier_length_m});
    });
    tampa::stays([&](vec3 a, vec3 z) {
        cables.spindle(a,z,b::stay_radius_m,b::stay_radius_m,c::yellow,int(g::stay_sides));
    });
    Levels builder;
    const auto span=builder.mesh.material({.name="Cast spans",.roughness=d::concrete_roughness},
                                          deck::concrete(builder.mesh));
    builder.add(stone,span);
    for (auto& band : sides) builder.add(band,span);
    for (auto& field : supports) builder.add(field,span);
    builder.add(towers,span);
    builder.add(road,{.name="Road surface",.roughness=d::asphalt_roughness},
                deck::road(builder.mesh));
    builder.add(cables,{.name="Sunlit stays",.emissive=c::gold*d::emission,
                         .roughness=d::cable_roughness,.metallic=d::metallic},deck::jacket(builder.mesh));
    auto scene=builder.finish();
    if (cableDraw) *cableDraw=unsigned(scene.draws.size()-1);
    return scene;
}

// Only the distant side view uses filtered stays. The sockets, tower and
// deck remain solid, as do the round jackets nearby and down the span.
Scene stayCover() {
    Batch fan;
    tampa::fan::panels([&](const auto& a,const auto& b,const auto& v,const auto& w) {
        stay::facet(fan,a,b,v,w);
    });
    MeshBuilder builder;
    fan.submit(builder,{.name="Stay coverage",.emissive=c::gold*d::emission,
                        .roughness=d::cable_roughness,.metallic=d::metallic,
                        .blend=true,.doubleSided=true},stay::coverage(builder));
    return builder.finish();
}

Scene bridgeFinish() {
    Layered center,rocks;
    Sections poles,paint;
    center.repeat=alloy::metres;
    rocks.repeat=bath_paint::rock_repeat_m;
    for (auto& band : poles) band.repeat=alloy::metres;
    for (auto& lane : paint) lane.repeat=d::repeat_m;
    for (const auto& path : tampa::boardwalks()) rails(region(poles,path.front().frame.s),path);
    const auto& stations = tampa::stations();
    for (std::size_t i = 1; i < stations.size(); ++i) {
        const auto& a=stations[i-1];
        const auto& z=stations[i];
        finish(region(paint,a.s),region(poles,a.s),a,z);
    }
    for (float s = stations.front().s; s + d::dash_m < stations.back().s; s += d::pitch_m) {
        const auto a = tampa::section(s), z = tampa::section(s + d::dash_m);
        for (const auto side : {-1.f, 1.f})
            stripe(region(paint,s), a, z, side*d::lane_center_m, d::line_m, d::paint_y_m, c::white);
    }
    for (float s = stations.front().s; s + d::joint_width_m < stations.back().s; s += d::joint_pitch_m) {
        const auto a = tampa::section(s), z = tampa::section(s + d::joint_width_m);
        stripe(region(paint,s), a, z, 0, b::width_m, d::paint_y_m + d::scuff_y_m, c::slate);
    }
    int sign = 1;
    for (float s = stations.front().s; s < stations.back().s; s += d::lamp_pitch_m) {
        lamp(region(poles,s), tampa::section(s), float(sign));
        sign = -sign;
    }
    tampa::stays([&](vec3 a, vec3 z) { socket(center,a,z); });
    Random rng{std::uint32_t(d::seed)};
    for (float s : {-tampa::halfSpan, tampa::halfSpan}) {
        const auto f = tampa::section(s);
        const auto mast = f.site(0, bridge_facts::height_m + d::cap_m);
        center.spindle(mast, mast + up*d::beacon_m, d::stud_radius_m,
                  d::stud_radius_m, c::beacon, int(d::facets), true);
        // Seat the whole apron against the part of the sloped base
        // above the waterline, so individual rocks cannot float offshore.
        const auto shore=(d::foundation_radius_m+d::rock_ring_m)*.5f;
        for (unsigned k=0;k<unsigned(d::rock_count);++k) {
            const auto axis=horizontal(circle((float(k)+rng.unit())*turn/d::rock_count));
            const auto p=f.site(0,0)+axis*rng.range(d::foundation_radius_m,shore);
            const auto radius=d::rock_radius_m*rng.range(d::pier_taper,d::foot_spread);
            const auto rise=rng.range(d::collar_m,d::pier_sill_m);
            const auto first=rocks.next();
            rocks.spindle(-up*radius,up*rise,radius,radius*d::pylon_batter,
                          glm::mix(c::slate,c::salt,rng.unit()),int(d::facets),true);
            deck::place(rocks,first,p,{axis*g::rock_flat-up*g::rock_slope,up,glm::cross(axis,up)});
        }
    }
    Levels builder;
    const auto markings=builder.mesh.material({.name="Lane markings",.roughness=d::asphalt_roughness},
                                              deck::road(builder.mesh));
    const auto steel=builder.mesh.material({.name="Steel fittings",.roughness=d::steel_roughness,
                                             .metallic=d::metallic},rolled(builder.mesh));
    for (auto& lane : paint) builder.add(lane,markings);
    for (auto& band : poles) builder.add(band,steel);
    builder.add(center,steel);
    builder.add(rocks,{.name="Stone apron"},bathFinish(builder.mesh,false));
    return builder.finish();
}
} // namespace world::detail
