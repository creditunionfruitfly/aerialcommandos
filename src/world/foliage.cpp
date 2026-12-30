#include "canopy.hpp"
#include "detail.hpp"
#include "fronds.hpp"
#include "geo.hpp"
#include "grass.hpp"
#include "leaf.hpp"
#include "woodland.hpp"
#include "plants.hpp"
#include "runway.hpp"

namespace world::detail {
namespace {
namespace a = airfield;
namespace c = canopy;
namespace f = fronds;
namespace p = plants;
constexpr float ground = runway::center.y - a::apron_drop_m;

// Stands darken the grass beneath the trees. Bake this field once
// so the ground receives the same shade in every quality profile.
struct Shade {
    static constexpr int cols = int(2*c::occlusion_extent_m.x/c::occlusion_step_m);
    static constexpr int rows = int(2*c::occlusion_extent_m.z/c::occlusion_step_m);
    std::vector<float> shade;

    static vec2 cell(vec2 at) {
        return (at+xz(c::occlusion_extent_m))/c::occlusion_step_m;
    }
    float sample(vec2 at) const {
        const vec2 p = glm::clamp(cell(at),vec2(0),vec2(cols-2,rows-2));
        const auto w = glm::fract(p);
        const auto i = std::size_t(int(p.x)+int(p.y)*cols);
        return 1.f - c::occlusion_strength * std::lerp(std::lerp(shade[i],shade[i+1],w.x),
                                                       std::lerp(shade[i+cols],shade[i+cols+1],w.x),w.y);
    }
    void stamp(vec2 at, float radius) {
        const auto p = cell(at);
        const float r = radius*c::occlusion_spread/c::occlusion_step_m;
        for (int j = std::max(0,int(p.y-r)); j <= std::min(rows-1,int(p.y+r)); ++j) {
            for (int i = std::max(0,int(p.x-r)); i <= std::min(cols-1,int(p.x+r)); ++i) {
                const float weight = 1.f-glm::smoothstep(0.f,r,glm::distance(p,vec2(i,j)));
                auto& value = shade[std::size_t(j*cols+i)];
                value = std::max(value,weight);
            }
        }
    }
    Shade() : shade(cols*rows) {
        const auto& cover = woodland::forest();
        for (const auto& t : cover.trees) stamp(xz(t.base),t.radius);
        for (const auto& t : cover.palms) stamp(xz(t.crown()),f::frond_m);
    }
};

struct Grove {
    Random random{std::uint32_t(f::seed)};
    Batch trunks, canopy, leaves;
    void hardwood(const woodland::Tree& tree) {
        const auto [base,r,h,phase] = tree;
        const auto shift = horizontal(circle(phase))*r*c::lean;
        const auto foot = base + up*h*c::lower;
        const auto center = base + up*h*c::shoulder + shift;
        const auto tip = base + up*h*c::cap + shift;
        const auto main = glm::mix(c::bay,c::cedar,random.unit());
        const auto fresh = glm::mix(main,c::fern,random.unit()*c::fresh);
        const auto shade = glm::mix(c::shade,main,c::base_shade);
        trunks.rod(base,center,c::bark_m,c::bark_m*c::falloff,a::bark,int(c::branch_sides));

        // A closed core holds detail from directly overhead. Around it, broad
        // boughs tilt outward and overlap along the edge of the crown.
        const auto first = canopy.next();
        canopy.mesh.vertices.push_back({foot,-up,{}, {1,0,0,1}, {shade*c::underside,1}});
        canopy.mesh.vertices.push_back({tip,up,{}, {1,0,0,1}, {main,1}});
        const auto sides = unsigned(c::crown_sides);
        for (unsigned j = 0; j < sides; ++j) {
            const auto axis = horizontal(circle(phase+turn*float(j)/c::crown_sides));
            const auto spread = r*random.range(c::shoulder,c::cap);
            const auto point = center + axis*spread + up*r*random.range(-c::tilt,c::tilt);
            const auto tangent = glm::cross(up,axis);
            const auto normal = glm::normalize(axis+up*c::tilt);
            canopy.mesh.vertices.push_back({point,normal,{}, {tangent,1}, {shade,1}});
            const auto l = first+2+j, k = first+2+((j+1)%sides);
            canopy.face(first,l,k);
            canopy.face(first+1,k,l);
        }
        for (int j = 0; j < int(c::outer_lobes); ++j) {
            const auto angle = phase+turn*(float(j)+random.range(-c::tilt,c::tilt))/c::outer_lobes;
            const auto axis = horizontal(circle(angle));
            const auto tangent = glm::cross(up,axis);
            const float length = r*random.range(c::cap,c::lobe_size);
            const auto branch = center + axis*r*c::shoulder + up*r*random.range(-c::tilt,c::tilt);
            const auto slope = (up - axis*c::slant)*length;
            const auto color = glm::mix(main,fresh,random.unit());
            leaf::card(leaves,leaf::Plant::bough,branch-slope,branch+slope,tangent*length,shade,color);
        }
    }

    void palm(const woodland::Palm& palm) {
        const float radius = f::trunk_m*palm.height/f::palm_max_m;
        const auto trunk = [&](float t) { return palm.trunk(t); };
        for (int i = 0; i < int(p::palm_segments); ++i) {
            const float t = float(i)/p::palm_segments, u = float(i+1)/p::palm_segments;
            trunks.rod(trunk(t),trunk(u),radius*(2.f-t),radius*(2.f-u),
                       a::bark*random.range(f::height_low,1.f+f::tip_tint),int(p::palm_sides));
        }
        const auto crown = trunk(1);
        trunks.rod(crown-up*f::crown_m,crown+up*f::crown_m,f::crown_m,radius,f::leaf_base,int(p::palm_sides));
        const float phase = random.unit()*turn;
        for (int i = 0; i < int(p::frond_count); ++i) {
            const float angle = phase + turn*(float(i)+random.range(-f::turn_jitter,f::turn_jitter))/p::frond_count;
            const vec3 branch = horizontal(circle(angle));
            const float length = f::frond_m*random.range(f::height_low,1.f+f::turn_jitter);
            const float drop = random.range(f::droop_min,f::droop_max);
            const auto tip = drop > 1.f+f::tip_tint ? f::aged : f::sunny;
            const auto tint = glm::mix(f::leaf_base, tip, random.unit());
            const auto span = glm::cross(branch,up)*f::frond_half_width_m;
            const auto blade = [&](float t) { return crown+length*t*(branch+up*(f::frond_pitch-drop*t)); };
            const auto tangent = glm::normalize(span);
            for (int j = 0; j <= int(p::frond_steps); ++j) {
                const auto start = leaves.next();
                const float t = float(j)/p::frond_steps;
                const auto along = branch + up*(f::frond_pitch - 2.f*drop*t);
                const auto normal = glm::normalize(glm::cross(tangent,along));
                for (float sign : {-1.f,1.f}) {
                    const auto uv = leaf::Atlas::uv(leaf::Plant::palm,{.5f+.5f*sign,t});
                    leaves.mesh.vertices.push_back({blade(t)+span*sign,normal,uv,{tangent,1},
                                                    {tint*(1.f+f::tip_tint*t),1}});
                }
                if (j == 0) continue;
                leaves.face(start-2,start-1,start);
                leaves.face(start,start-1,start+1);
            }
        }
    }

    void reed(vec3 base, bool mown) {
        const float h = mown ? random.range(f::mown_min_m,f::mown_max_m) : random.range(f::reed_min_m,f::reed_max_m);
        const vec3 tint = glm::mix(f::green,f::straw,random.unit());
        const auto plant = mown ? leaf::Plant::grass : leaf::Plant::reed;
        const float phase = random.unit()*turn;
        for (float angle : {phase,phase+turn*.25f}) {
            const vec3 d = horizontal(circle(angle));
            const auto p = base + h*(up+glm::cross(up,d)*f::reed_drift);
            leaf::card(leaves,plant,base,p,d*(h*f::reed_width*.5f),tint*c::base_shade,tint);
        }
    }

    void understory() {
        for (int i = 0; i < int(f::reed_groups); ++i) {
            const auto shore = loofah::shore(turn*random.unit());
            const auto sheltered = bank::at(shore, a::water).shell < littoral::exposure_limit;
            const auto radius = sheltered && random.unit() < littoral::wet_reeds ?
                                random.range(littoral::reed_edge,littoral::strand) :
                                random.range(a::sand-a::shore_width,c::bank_limit);
            const auto origin = shore * radius;
            for (int j = 0; j < int(f::group_density); ++j) {
                const auto ray = circle(turn*random.unit());
                const auto q = origin + ray*(random.unit()*f::group_extent_m);
                if (loofah::radius(q.x,q.y) < a::water) reed(woodland::root(q),false);
            }
        }
        for (int i = 0; i < int(f::mown_groups); ++i) {
            const auto z = random.range(-a::taxi_half_m, a::taxi_half_m);
            if (std::abs(std::remainder(z,a::taxi_spacing_m)) < a::taxi_width_m) continue;
            const auto x = random.range(runway::width_m*.5f+p::clearance_m, a::taxi_east_m-a::taxi_width_m);
            for (int j = 0; j < int(f::mown_density); ++j) {
                const auto ray = circle(random.unit()*turn);
                const auto q = vec2(i%2 ? x : -x,z) + ray*(f::mown_spread_m*random.unit());
                reed(horizontal(q,ground),true);
            }
        }
    }
};

template<unsigned size>
Scene plant(const woodland::Forest& cover, bool undergrowth) {
    Grove grove;
    for (const auto& tree : cover.trees) grove.hardwood(tree);
    for (const auto& palm : cover.palms) grove.palm(palm);
    if (undergrowth) grove.understory();
    MeshBuilder builder;
    grove.trunks.submit(builder, {.name = "Palm bark"});
    grove.canopy.submit(builder, {.name = "Coastal hammock"});
    grove.leaves.submit(builder, {.name = "Fronds and reeds", .roughness = leaf_map::leaf_roughness,
                                  .normalScale = leaf_map::normal_strength, .cutoff = leaf_map::cutoff,
                                  .doubleSided = true}, leaf::Sheet<size>{}.finish(builder));
    return builder.finish();
}
} // namespace

float canopyShade(vec2 position) {
    static const Shade cover;
    return cover.sample(position);
}

Scene vegetation() { return plant<unsigned(leaf_map::edge)>(woodland::forest(),true); }
Scene vegetation(const woodland::Forest& cover) { return plant<unsigned(c::grove_pixels)>(cover,false); }
} // namespace world::detail
