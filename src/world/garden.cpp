#include "bath_finish.hpp"
#include "spring.hpp"

namespace world::detail {
namespace {
namespace b = bath;
namespace p = bath_paint;
constexpr vec3 east{1,0,0}, south{0,0,1};

struct Garden {
    Random random{std::uint32_t(b::seed)};
    Batch wet, wood, paper, leaves;

    // Three rings of different radii give a dark undercut, a broad shoulder
    // and a honed top. Adjacent stones have different bearings and heights.
    void stone(vec3 foot, float size) {
        const auto axis = circle(random.unit()*turn);
        const vec2 off{-axis.y,axis.x};
        const auto top = size*b::stone_height*random.range(b::scale_low,1.f);
        const float taper = random.range(b::stone_flat,1.f);
        const auto color = p::basalt*random.range(b::scale_low,1.f+b::noise);
        const auto first = wet.next();
        const auto sides = unsigned(b::stone_sides);
        for (unsigned i = 0; i < sides; ++i) {
            const auto cs = circle(turn*float(i)/b::stone_sides);
            const auto d = axis*cs.x + off*(cs.y*taper);
            const auto drift = noise(int(i),int(random.index));
            const auto n = horizontal(glm::normalize(axis*cs.x + off*(cs.y/taper)));
            const vec4 tangent{glm::cross(n,up),1};
            const auto row = [&](float radius, float h, vec3 normal, float brightness) {
                const auto v = foot + horizontal(d*size*(radius+b::noise*drift),top*h);
                wet.mesh.vertices.push_back({v,glm::normalize(normal),xz(v)/wet.repeat,tangent,
                                             {color*brightness,1}});
            };
            row(b::stone_foot,-b::stone_shoulder,n-up*b::lean,p::darkening);
            row(1,b::stone_shoulder,n+up*b::lean,1);
            row(b::stone_cap,1+b::noise*drift,up+n*b::lean,1+b::noise);
            const auto j = first+i*3, k = first+((i+1)%sides)*3;
            for (unsigned q : {0u,1u}) {
                wet.face(j+q,j+q+1,k+q);
                wet.face(k+q,j+q+1,k+q+1);
            }
        }
        const auto center = wet.next();
        wet.mesh.vertices.push_back({foot+up*top,up,xz(foot)/wet.repeat,{east,-1},{color,1}});
        for (unsigned i = 0; i < sides; ++i)
            wet.face(center,first+3*((i+1)%sides)+2,first+3*i+2);
    }

    void edges() {
        for (bool outer : {false,true}) {
            const auto count = outer ? b::shore_stones : b::small_stones;
            for (int i = 0; i < int(count); ++i) {
                const float a = turn*(float(i)+random.range(-b::noise,b::noise))/count;
                const auto d = circle(a);
                if (outer ? random.unit() < b::stone_gaps : d.y < -b::fern_gate) continue;
                const auto at = outer ? spring::ring(a,1) : spring::pool(a)*b::rim_base;
                const auto size = outer ? b::shore_stone_m : b::pool_stone_m;
                stone(horizontal(at,outer ? 0.f : b::root_m),size*random.range(b::scale_low,1.f+b::noise));
            }
        }
        const float stride = b::paver_side_m;
        const float width = stride-b::paver_gap_m;
        for (int j = 0; j < int(b::steps); ++j) {
            for (int i = 0; i < int(b::pavers); ++i) {
                const float x = (float(i)+.5f-b::pavers*.5f)*stride;
                const float z = -b::basin_m.z-b::paver_margin_m-(float(j)+.5f)*stride;
                wet.box({x,b::deck_m-b::paver_depth_m*.5f,z},{width,b::paver_depth_m,width},
                        p::wet*(1+b::noise*noise(i,j)));
            }
        }
    }

    void frond(vec3 at, float angle, float scale = 1) {
        const auto d = horizontal(circle(angle)), across = glm::cross(d,up);
        const auto tip = random.range(b::scale_low,b::leaf_pitch);
        const float length = scale*b::leaf_reach_m*random.range(b::scale_low,1+b::noise);
        const auto color = glm::mix(p::leaf,p::lime,random.unit());
        const auto center = [&](float t) { return at + t*length*(d+up*tip*(b::leaf_lift-t)); };
        for (float side : {-1.f,1.f}) {
            const auto rim = [&](float t) {
                const auto w = scale*b::leaf_span_m*(b::leaf_taper+std::sin(turn*.5f*t));
                return center(t)+w*(side*across-up*b::leaf_fold);
            };
            for (int i = 0; i < int(b::leaf_steps); ++i) {
                const auto a = float(i)/b::leaf_steps, z = float(i+1)/b::leaf_steps;
                const auto tint = color*std::lerp(p::darkening,1.f,z);
                if (side < 0) leaves.quad(rim(a),center(a),center(z),rim(z),tint);
                else leaves.quad(center(a),rim(a),rim(z),center(z),tint);
            }
        }
    }

    void grove() {
        for (int i = 0; i < int(b::broad_fronds); ++i) {
            const float angle = turn*(float(i)+random.unit())/b::broad_fronds;
            if (circle(angle).y < -b::fern_gate) continue;
            const auto origin = spring::ring(angle,b::circlet + random.range(-b::lean,b::lean));
            if (origin.x > 0 && std::abs(origin.y-b::boardwalk_z_m) < b::width_m) continue;
            const auto at = horizontal(origin,spring::height(origin)-b::root_m);
            for (int j = 0; j < int(b::leaf_count); ++j)
                frond(at,turn*(float(j)+random.unit())/b::leaf_count,random.range(b::low,b::tall));
        }
        for (float side : {-1.f,1.f}) {
            const auto at = b::rear*vec3(side,1,1)+up*b::root_m;
            for (int j = 0; j < int(b::leaf_count); ++j)
                frond(at,turn*(float(j)+random.unit())/b::leaf_count,b::tall);
        }
        for (int i = 0; i < int(b::reed_patches); ++i) {
            const float sign = i%2 ? 1.f : -1.f;
            const float angle = sign*random.range(b::reed_tilt,b::fern_gate);
            const auto group = circle(angle)*xz(b::basin_m)*b::reed_radius;
            const auto origin = vec2(i%4 > 1 ? -group.x : group.x,group.y);
            for (int j = 0; j < int(b::reed_count); ++j) {
                auto d = circle(random.unit()*turn);
                auto leaf = origin + d*b::cluster_m*random.unit();
                auto base = horizontal(leaf,spring::height(leaf)-b::root_m);
                auto stem = horizontal(d*b::reed_tilt,b::growth_m*random.range(b::scale_low,1.f));
                auto head = base+stem;
                leaves.rod(base,head,b::stalk_m,b::stalk_m,p::stalk,int(b::stem_sides));
                leaves.rod(head,head+up*b::bud_height_m,b::bud_m,b::stalk_m,p::trim,int(b::stem_sides),true);
                if (random.unit()<b::fern_cluster) frond(base,random.unit()*turn);
            }
        }
    }
};

void pier(Batch& wood) {
    const float pitch = (b::end_m-b::start_m)/b::pier_boards;
    const vec3 side = south*b::width_m*.5f, base = up*b::plank_m;
    for (int i = 0; i < int(b::pier_boards); ++i) {
        const float begin = b::start_m + float(i)*pitch + b::board_gap_m*.5f;
        const auto a = spring::board(begin), c = spring::board(begin+pitch-b::board_gap_m);
        const auto tint = p::cedar*(1+noise(i,0)*p::plank_variance);
        wood.quad(c+side,c-side,a-side,a+side,tint);
        wood.quad(a-side-base,a+side-base,a+side,a-side,p::dark);
        wood.quad(c+side-base,c-side-base,c-side,c+side,p::dark);
        wood.quad(a+side-base,c+side-base,c+side,a+side,tint);
        wood.quad(c-side-base,a-side-base,a-side,c-side,tint);
    }
    for (float sign : {-1.f,1.f}) {
        vec3 previous{};
        for (int i = 0; i <= int(b::posts); ++i) {
            auto at = spring::board(std::lerp(b::start_m,b::end_m,float(i)/b::posts))+side*sign;
            wood.rod(at-up*(at.y+b::footing_m),at+up*b::handrail_m,b::post_radius_m,b::post_radius_m,
                     p::dark,int(b::rod_sides),true);
            if (i > 0) {
                for (float y : {b::handrail_m,b::lower_rail_m})
                    wood.rod(previous+up*y,at+up*y,b::handrail_r_m,b::handrail_r_m,p::trim,int(b::stem_sides));
            }
            previous = at;
        }
    }
}

void lamps(Batch& wood, Batch& paper) {
    const vec3 rail(0,b::rail_height_m,b::lantern_z_m);
    const float extent = b::lantern_pitch_m*1.5f;
    wood.box(rail,{extent*2,b::foot_m,b::foot_m},p::trim);
    for (float side : {-1.f,1.f})
        wood.box({side*extent,b::rail_height_m*.5f,b::lantern_z_m},{b::foot_m,b::rail_height_m,b::foot_m},p::dark);
    const auto parts = int(b::lantern_sides);
    for (float x : {-b::lantern_pitch_m,0.f,b::lantern_pitch_m}) {
        const float h = x == 0 ? b::lantern_high_m : b::lantern_low_m;
        const vec3 bottom(x,h-b::lantern_length_m*.5f,b::lantern_z_m);
        const auto lid = bottom+up*b::lantern_length_m;
        wood.rod(lid,rail+east*x,b::wire_m,b::wire_m,p::dark,int(b::rod_sides));
        const auto r = [](float t) {
            return b::lantern_radius_m*std::lerp(b::lantern_min,1.f,std::sin(turn*.5f*t));
        };
        for (int i = 0; i < int(b::lantern_bands); ++i) {
            const float a = float(i)/b::lantern_bands, z = float(i+1)/b::lantern_bands;
            paper.rod(bottom+up*(b::lantern_length_m*a),bottom+up*(b::lantern_length_m*z),
                      r(a),r(z),p::warm,parts);
        }
        for (int i = 0; i <= int(b::lantern_rings); ++i) {
            const float t = float(i)/b::lantern_rings;
            const auto level = bottom+up*(b::lantern_length_m*t);
            const float radius = r(t)+b::wire_m*.5f;
            wood.rod(level-up*b::wire_m*.5f,level+up*b::wire_m*.5f,radius,radius,p::dark,parts,
                     i == 0 || i == int(b::lantern_rings));
        }
    }
}

void screens(Batch& wood, Batch& paper) {
    const auto half = b::span_m*.5f;
    const auto upper = b::gallery+up*b::porch_m;
    const float pitch = b::span_m.z/b::gallery_planks;
    for (int i = 0; i < int(b::gallery_planks); ++i) {
        const auto z = (float(i)+.5f)*pitch-half.z;
        wood.box(upper+vec3(0,b::bevel_m*.5f,z),{b::span_m.x,b::bevel_m,pitch-b::board_gap_m},p::cedar);
    }
    const auto panel = upper - south*(half.z-b::stud_m-b::screen_m);
    const auto height = b::span_m.y-b::porch_m;
    const auto pane = b::span_m.x/b::bays;
    for (int i = 0; i < int(b::bays); ++i) {
        if (i == int(b::bays)/2) continue;
        const auto corner = panel + vec3(float(i)*pane-half.x+b::inset_m,b::threshold_m,-b::bevel_m);
        const auto x = east*(pane-2*b::inset_m), y = up*(height-2*b::threshold_m);
        paper.quad(corner,corner+x,corner+x+y,corner+y,p::paper);
    }
    const auto count = b::bays*b::screen_bars;
    for (int i = 1; i < int(count); ++i) {
        const auto x = float(i)*b::span_m.x/count-half.x;
        wood.box(panel+vec3(x,height*.5f,0),{b::screen_m,height,b::screen_m},p::dark);
    }
    for (int j = 1; j < int(b::screen_bars); ++j) {
        const auto y = height*float(j)/b::screen_bars;
        wood.box(panel+vec3(0,y,b::screen_m*.5f),{b::span_m.x,b::screen_m,b::screen_m},p::trim);
    }
    for (int k = 0; k < int(b::eave_beams); ++k) {
        const auto x = spring::roofWidth*((float(k)+.5f)/b::eave_beams-.5f);
        for (float sign : {-1.f,1.f}) {
            const auto offset = east*x+up*b::roof_m;
            wood.rod(spring::peak+offset,spring::eave(sign)+offset,b::foot_m,b::foot_m,
                     p::tiles,int(b::rod_sides),true);
        }
    }
}
} // namespace

Scene garden() {
    Garden g;
    g.wet.repeat = p::rock_repeat_m;
    g.wood.repeat = p::grain_m;
    g.edges();
    g.grove();
    pier(g.wood);
    lamps(g.wood,g.paper);
    screens(g.wood,g.paper);
    MeshBuilder builder;
    g.wet.submit(builder,{.name="Wet coping",.roughness=p::wet_roughness,.coat=p::wet_coat},bathFinish(builder,false));
    g.wood.submit(builder,{.name="Bath joinery",.roughness=p::wood_roughness},bathFinish(builder,true));
    g.paper.submit(builder,{.name="Lanterns",.emissive=p::light,.roughness=p::dry_roughness});
    g.leaves.submit(builder,{.name="Bath fronds",.roughness=p::dry_roughness,.doubleSided=true});
    return builder.finish();
}
} // namespace world::detail
