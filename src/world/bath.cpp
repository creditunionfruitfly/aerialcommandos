#include "bath_finish.hpp"
#include "bank.hpp"
#include "spring.hpp"

namespace world::detail {
namespace {
namespace b = bath;
namespace p = bath_paint;
constexpr vec3 east{1,0,0}, south{0,0,1};

// A closed rim and a recessed floor. The ocean grid still owns the surface
// and uses the same waterline for the basin, the lake and the boardwalk.
void islandBed(Batch& bed) {
    const auto pool = [](float a) { return horizontal(spring::pool(a), b::coping_m); };
    const auto wall = [&](float a) { return horizontal(spring::pool(a)*b::bed_scale,-b::depth_m); };
    const auto at = [](float a, float t) { return horizontal(spring::ring(a,t), spring::deck(t)); };
    const auto point = [&](vec3 v) {
        bed.mesh.vertices.push_back({v,up,xz(v)/bed.repeat,{east,-1},{p::pool,1}});
    };
    const auto origin = bed.next();
    point(-up*b::depth_m);
    for (int i = 0; i < int(b::columns); ++i) point(wall(turn*float(i)/b::columns));
    for (unsigned i = 0; i < unsigned(b::columns); ++i) {
        const unsigned next = (i+1)%unsigned(b::columns);
        bed.face(origin,origin+1+next,origin+1+i);
        const auto a = turn*float(i)/b::columns, z = turn*float(next)/b::columns;
        vec3 start = pool(a), end = pool(z);
        bed.quad(wall(a),wall(z),end,start,p::basalt);
        const auto band = [&](float t, vec3 tint) {
            const auto x = at(a,t), y = at(z,t);
            bed.quad(start,end,y,x,tint);
            start = x;
            end = y;
        };
        for (int ring = 1; ring <= int(b::slope_layers); ++ring) {
            const auto radius = std::lerp(b::rim_stain*b::basin_m.x/b::outer_m.x,b::flat,
                                          float(ring-1)/(b::slope_layers-1));
            band(radius,p::sand);
        }
        for (float r : {b::slope,b::shore_edge}) {
            const float from = r == b::slope ? b::flat : b::slope;
            for (int part = 1; part <= int(b::terrace_steps); ++part) {
                const auto t = std::lerp(from,r,float(part)/b::terrace_steps);
                band(t,glm::mix(p::sand,p::dune,glm::smoothstep(b::flat,b::slope,t)));
            }
        }
        bed.quad(start,end,end-up*b::skirt_m,start-up*b::skirt_m,p::basalt);
    }
    for (auto& v : bed.mesh.vertices) {
        const auto pos = xz(v.position);
        const auto axes = xz(b::basin_m);
        const auto inner = glm::length(pos/axes);
        if (inner < b::rim_stain && glm::dot(xz(v.normal),xz(v.normal)) > 0) {
            const auto slope = (1-b::bed_scale)/(b::depth_m+b::coping_m);
            v.normal = glm::normalize(horizontal(-glm::normalize(pos/axes)/axes,slope));
            v.tangent = {glm::normalize(glm::cross(v.normal,up)),1};
            v.uv = pos/bed.repeat;
            const auto edge = glm::smoothstep(-b::depth_m,0.f,v.position.y);
            v.color = {glm::mix(p::pool,p::basalt,edge),1};
            continue;
        }
        if (v.normal.y <= 0) continue;
        const vec2 tilt = pos/p::grain_warp_m;
        const float n = bank::field(tilt);
        v.uv = pos / bed.repeat + p::silt_weight*vec2(n,bank::field({-tilt.y,tilt.x}));
        v.tangent = {glm::normalize(east - v.normal*glm::dot(v.normal,east)),-1};
        const auto outer = glm::length(pos/xz(b::outer_m));
        const float damp = 1-glm::smoothstep(1.f,b::rim_stain,inner+n*b::noise);
        const float grass = glm::smoothstep(p::margin,b::slope,outer+n*p::silt_weight);
        const auto stone = glm::mix(glm::mix(p::sand,p::dune,grass),p::wet,damp);
        v.color = {(v.position.y < 0 ? p::pool : stone)*(1+n*p::stone_noise),1};
    }
}

void gallery(Batch& wood) {
    const auto half = b::span_m*.5f;
    const auto floor = b::gallery+up*b::porch_m;
    wood.box(floor-up*b::joist_m*.5f,{b::span_m.x,b::joist_m,b::span_m.z},p::dark);
    const float width = b::span_m.x/b::bays;
    const float reach = half.z-b::stud_m;
    const float support = b::span_m.y+b::ridge_m*(1-reach/(half.z+b::eave_m));
    for (float side : {-1.f,1.f}) {
        wood.box(b::gallery+vec3(0,support-b::joist_m*.5f,side*reach),
                 {b::span_m.x+b::eave_m,b::joist_m,b::stud_m},p::dark);
    }
    for (int i = 0; i <= int(b::bays); ++i) {
        const float x = width*float(i)-half.x;
        for (float side : {-1.f,1.f}) {
            const vec3 foot = b::gallery+vec3(x,0,side*reach);
            wood.box(foot+up*(support*.5f),{b::stud_m,support,b::stud_m},p::cedar);
            for (float sign : {-1.f,1.f}) {
                if ((sign < 0 && !i) || (sign > 0 && i == int(b::bays))) continue;
                const auto end = foot+up*(support-b::joist_m)+east*(sign*b::threshold_m);
                wood.rod(foot+up*(support-b::joist_m-b::threshold_m),end,
                         b::foot_m,b::foot_m,p::cedar,int(b::stem_sides));
            }
        }
        if (i == int(b::bays)) continue;
        const auto center = floor+vec3(x+width*.5f,(b::span_m.y-b::porch_m)*.5f,-half.z+b::stud_m);
        wood.box(center,{width,b::span_m.y-b::porch_m,b::screen_m},p::paper);
    }
    // Closed gable panels and an overhanging ridge.
    for (float side : {-1.f,1.f}) {
        const vec3 e = spring::eave(side), x = east*(side*spring::roofWidth*.5f), rise = up*b::roof_m;
        const vec3 top = spring::peak;
        wood.quad(e-x+rise,e+x+rise,top+x+rise,top-x+rise,p::tiles);
        wood.quad(top-x,top+x,e+x,e-x,p::dark);
        wood.quad(e-x,e+x,e+x+rise,e-x+rise,p::trim);
        wood.quad(e+x,top+x,top+x+rise,e+x+rise,p::dark);
        wood.quad(top-x,e-x,e-x+rise,top-x+rise,p::dark);
        wood.box(e-up*b::stud_m*.5f,{spring::roofWidth,b::stud_m,b::stud_m},p::cedar);
    }
    const auto top = spring::peak+up*b::roof_m;
    const vec3 end = east*(spring::roofWidth*.5f+b::stud_m);
    wood.rod(top-end,top+end,b::ridge_radius_m,b::ridge_radius_m,p::tiles,int(b::rod_sides),true);
}

void boardwalk(Batch& wood) {
    const vec3 side = south*b::width_m*.5f;
    const vec3 lift = up*b::plank_m, base = up*b::deck_timber_m;
    auto a = spring::board(b::start_m)-lift;
    for (int i = 1; i <= int(b::posts); ++i) {
        const float x = std::lerp(b::start_m,b::end_m,float(i)/b::posts);
        const auto c = spring::board(x)-lift;
        wood.quad(a+side,c+side,c-side,a-side,p::dark);
        wood.quad(a-side-base,c-side-base,c+side-base,a+side-base,p::dark);
        wood.quad(a+side-base,c+side-base,c+side,a+side,p::cedar);
        wood.quad(c-side-base,a-side-base,a-side,c-side,p::cedar);
        a = c;
    }
}
} // namespace

Scene bathhouse() {
    Batch bed, wood;
    bed.repeat = p::rock_repeat_m;
    wood.repeat = p::grain_m;
    islandBed(bed);
    gallery(wood);
    boardwalk(wood);
    MeshBuilder builder;
    bed.submit(builder,{.name="Bath terrace",.roughness=p::dry_roughness},bathFinish(builder,false));
    wood.submit(builder,{.name="Cedar gallery",.roughness=p::wood_roughness},bathFinish(builder,true));
    return builder.finish();
}
} // namespace world::detail
