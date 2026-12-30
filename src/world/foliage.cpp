#include "canopy.hpp"
#include "bark.hpp"
#include "levels.hpp"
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
namespace w = wood_detail;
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

// Keep each draw compact enough for the stage to cull trees behind the
// camera and select detail by projected size across the district.
struct Stand {
    Layered trunks, palms, canopy, leaves;
    Stand() { trunks.repeat = palms.repeat = w::bark_repeat_m; }
};

struct Grove {
    Random random{std::uint32_t(f::seed)};
    std::vector<Stand> stands;
    explicit Grove(const woodland::Forest& cover)
        : stands(cover.trees.size() < std::size_t(w::sector_minimum) ? 1 : 4) {}

    Stand& at(vec3 point) {
        if (stands.size()==1) return stands.front();
        return stands[(point.x>0 ? 1u : 0u) + (point.z>0 ? 2u : 0u)];
    }

    void hardwood(const woodland::Tree& tree) {
        const auto [base,r,h,phase] = tree;
        auto& stand = at(base);
        auto& trunks = stand.trunks;
        auto& canopy = stand.canopy;
        const auto shift = horizontal(circle(phase))*r*c::lean;
        const auto foot = base + up*h*c::lower;
        const auto center = base + up*h*c::shoulder + shift;
        const auto tip = base + up*h*c::cap + shift;
        const auto main = glm::mix(c::bay,c::cedar,random.unit());
        const auto fresh = glm::mix(main,c::fern,random.unit()*c::fresh);
        const auto shade = glm::mix(c::shade,main,c::base_shade);
        trunks.spindle(base-up*w::root_depth_m,center,c::bark_m,c::bark_m*c::falloff,a::bark,int(w::stem_sides));
        const auto fork = trunks.mark();
        const auto joint = glm::mix(base,center,w::fork_base);
        for (int i=0; i<int(w::forks); ++i) {
            const auto axis = horizontal(circle(phase+turn*float(i)/w::forks));
            const auto end = base + up*h*w::fork_top + shift + axis*r*w::fork_reach;
            trunks.rod(joint,end,c::bark_m*w::fork_radius,c::bark_m*c::falloff,
                       a::bark*(1.f+c::tilt*noise(i,int(random.index))),int(c::branch_sides));
        }
        trunks.omitDistant(fork,r*(w::fork_reach+c::lean)+2*c::bark_m);

        // The canopy keeps a solid silhouette above the cutout boughs. Pull
        // the shoulder ring out from its distant slope. The longest pull is
        // a bound for the change back to the simpler triangles on departure.
        const auto first = canopy.next();
        const auto vertex = [&](vec3 position, vec3 normal, vec3 color) {
            const vec3 east(1,0,0);
            const auto tangent = glm::normalize(east-normal*normal.x);
            canopy.mesh.vertices.push_back({position,normal,xz(position)/w::crown_repeat_m,
                                             {tangent,normal.y>0 ? -1.f : 1.f},{color,1}});
        };
        vertex(foot,-up,shade*c::underside);
        vertex(tip,up,main);
        const auto sides = unsigned(c::crown_sides);
        const auto start = canopy.mark();
        float bound = 0;
        for (unsigned j=0; j<sides; ++j) {
            const auto axis = horizontal(circle(phase+turn*float(j)/c::crown_sides));
            const auto spread = r*random.range(c::shoulder,c::cap);
            const auto point = center + axis*spread + up*r*random.range(-c::tilt,c::tilt);
            const auto level = glm::mix(point,tip,w::shoulder_rise);
            const auto shoulder = horizontal(xz(center),level.y) + axis*spread*w::shoulder_reach;
            bound = std::max(bound,glm::distance(shoulder,level));
            vertex(point,glm::normalize(axis+up*c::tilt),shade);
            vertex(shoulder,glm::normalize(axis*w::shoulder_rise+up),glm::mix(shade,fresh,w::leaf_light));
            const auto a=first+2+2*j, b=first+2+2*((j+1)%sides);
            canopy.face(first,a,b);
            canopy.face(a,a+1,b);
            canopy.face(a+1,b+1,b);
            canopy.face(first+1,b+1,a+1);
        }
        canopy.simplify(start,bound,[&](auto face) {
            for (unsigned j=0; j<sides; ++j) {
                const auto a=first+2+2*j, b=first+2+2*((j+1)%sides);
                face(first,a,b);
                face(first+1,b,a);
            }
        });
        // Short staggered sprays around the skirt and flatter ones above.
        // A single tall card would touch the ground and hide every fork.
        const auto sprays = [&](int count, bool upper) {
            for (int j=0; j<count; ++j) {
                const auto angle=phase+turn*(float(j)+random.range(-c::tilt,c::tilt))/float(count);
                const auto axis=horizontal(circle(angle));
                const auto tangent=glm::cross(up,axis);
                const float width=r*random.range(w::lobe_min,c::lobe_size);
                const float rise=h*(upper ? w::tuft_height : 0.f)+r*random.range(-c::tilt,c::tilt)*w::skirt_height;
                const float reach=upper ? w::tuft_reach : random.range(c::shoulder,w::lobe_depth);
                const auto branch=center+axis*r*reach+up*rise;
                const auto slope=upper ? (up*w::tuft_tilt-axis)*width : (up-axis*c::slant)*width*w::lobe_depth;
                const auto color=glm::mix(main,fresh,random.unit());
                leaf::card(stand.leaves,leaf::Plant::bough,branch-slope,branch+slope,tangent*width,
                           upper ? main : shade,color);
            }
        };
        sprays(int(c::outer_lobes),false);
        sprays(int(w::tufts),true);
    }

    void palm(const woodland::Palm& palm) {
        auto& stand=at(palm.base);
        auto& trunks=stand.palms;
        auto& leaves=stand.leaves;
        const float radius = f::trunk_m*palm.height/f::palm_max_m;
        // Shared rings follow the curve and keep the scars continuous at
        // each joint. The distant mesh skips alternate rings and meridians.
        constexpr auto sides=unsigned(p::palm_sides), rings=unsigned(p::palm_segments);
        static_assert(sides%2==0 && sides>=6 && rings%2==0);
        const auto bottom=trunks.next();
        const auto start=trunks.mark();
        for (unsigned i=0; i<=rings; ++i) {
            const float t=float(i)/p::palm_segments;
            const auto at=palm.trunk(t)-up*(i==0 ? w::root_depth_m : 0.f);
            const auto axis=glm::normalize(up*palm.height+palm.bend*(1.f-t));
            const auto across=glm::normalize(glm::cross(axis,vec3(1,0,0)));
            const auto forward=glm::cross(axis,across);
            const auto tint=a::bark*random.range(f::height_low,1.f+f::tip_tint);
            for (unsigned j=0; j<=sides; ++j) {
                const float u=float(j)/p::palm_sides;
                const auto cs=j==sides ? vec2(1,0) : circle(turn*u);
                const auto side=across*cs.x+forward*cs.y;
                const auto tangent=forward*cs.x-across*cs.y;
                const auto point=at+side*(radius*(2.f-t));
                trunks.mesh.vertices.push_back({point,side,{u,t*palm.height/w::bark_repeat_m},{tangent,1},{tint,1}});
            }
        }
        const auto stem = [&](unsigned radial, unsigned vertical, auto face) {
            for (unsigned i=0; i<rings; i+=vertical) {
                for (unsigned j=0; j<sides; j+=radial) {
                    const auto a=bottom+i*(sides+1)+j,b=a+vertical*(sides+1);
                    face(a,a+radial,b+radial);
                    face(a,b+radial,b);
                }
            }
        };
        stem(1,1,[&](auto a,auto b,auto c0){trunks.face(a,b,c0);});
        const float error=2.f*radius*(1.f-std::cos(turn/p::palm_sides));
        trunks.middle.replace(trunks.mesh.indices,start,error,[&](auto face) { stem(2,1,face); });
        float straight=0;
        for (unsigned i=1; i<rings; i+=2) {
            for (unsigned j=0; j<sides; ++j) {
                const auto n=bottom+i*(sides+1)+j;
                const auto& v=trunks.mesh.vertices;
                const auto mid=(v[n-sides-1].position+v[n+sides+1].position)*.5f;
                straight=std::max(straight,glm::distance(v[n].position,mid));
            }
        }
        trunks.distant.replace(trunks.mesh.indices,start,error+straight,[&](auto face) { stem(2,2,face); });
        const auto crown=palm.crown();
        trunks.spindle(crown-up*f::crown_m,crown+up*f::crown_m,f::crown_m,radius,f::leaf_base,int(p::palm_sides));
        const float phase = random.unit()*turn;
        const auto collars=leaves.mark();
        for (int i=0; i<int(w::palm_sheaths); ++i) {
            const auto axis=horizontal(circle(phase+turn*float(i)/w::palm_sheaths));
            const auto root=crown+axis*radius;
            const auto tip=root+axis*w::sheath_spread_m-up*w::sheath_droop_m;
            leaf::card(leaves,leaf::Plant::palm,root,tip,glm::cross(axis,up)*w::sheath_width_m,
                       f::leaf_base,f::aged);
        }
        leaves.omitDistant(collars,w::sheath_spread_m+w::sheath_droop_m+w::sheath_width_m);
        for (int i = 0; i < int(p::frond_count); ++i) {
            const float angle = phase + turn*(float(i)+random.range(-f::turn_jitter,f::turn_jitter))/p::frond_count;
            const vec3 branch = horizontal(circle(angle));
            const float length = f::frond_m*random.range(f::height_low,1.f+f::turn_jitter);
            const float drop = random.range(f::droop_min,f::droop_max);
            const auto tip = drop > 1.f+f::tip_tint ? f::aged : f::sunny;
            const auto tint = glm::mix(f::leaf_base, tip, random.unit());
            const auto span = glm::cross(branch,up)*f::frond_half_width_m;
            const auto blade = [&](float t) { return crown+length*t*(branch+up*(f::frond_pitch-drop*t)); };
            // The central rib rises above the two hanging edges up close.
            // Keep the same leaflet UVs in the flatter, shorter index lists.
            constexpr auto steps = unsigned(p::frond_steps);
            constexpr auto mid = unsigned(w::mid_step), far = unsigned(w::high_step);
            static_assert(steps%mid==0 && steps%far==0 && far>mid);
            const auto first=leaves.next();
            const auto leafStart=leaves.mark();
            for (unsigned j=0; j<=steps; ++j) {
                const float t=float(j)/p::frond_steps;
                const float fold=w::fold_m*std::sin(.5f*turn*t);
                const auto along=branch+up*(f::frond_pitch-2.f*drop*t);
                for (float side : {-1.f,0.f,1.f}) {
                    const auto uv=leaf::Atlas::uv(leaf::Plant::palm,{.5f+.5f*side,t});
                    const auto tangent=glm::normalize(span-up*fold*side);
                    const auto normal=glm::normalize(glm::cross(tangent,along));
                    const auto point=blade(t)+span*side+up*(side==0 ? fold : 0.f);
                    leaves.mesh.vertices.push_back({point,normal,uv,{tangent,1},{tint*(1.f+f::tip_tint*t),1}});
                }
                if (j==0) continue;
                for (unsigned k : {0u,1u}) {
                    const auto v=first+3*j+k;
                    leaves.face(v-3,v-2,v);
                    leaves.face(v,v-2,v+1);
                }
            }
            const auto flatten = [&](Reduction& level, unsigned step) {
                const float dt=float(step)/p::frond_steps;
                const float bound=w::fold_m+length*drop*dt*dt*.25f;
                level.replace(leaves.mesh.indices,leafStart,bound,[&](auto face) {
                    for (unsigned j=step; j<=steps; j+=step) {
                        const auto a=first+3*(j-step), b=first+3*j;
                        face(a,a+2,b);
                        face(b,a+2,b+2);
                    }
                });
            };
            flatten(leaves.middle,mid);
            flatten(leaves.distant,far);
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
            leaf::card(at(base).leaves,plant,base,p,d*(h*f::reed_width*.5f),tint*c::base_shade,tint);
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
Planting plant(const woodland::Forest& cover, bool undergrowth) {
    Grove grove(cover);
    for (const auto& tree : cover.trees) grove.hardwood(tree);
    for (const auto& palm : cover.palms) grove.palm(palm);
    for (const auto reed : cover.reeds) grove.reed(reed,false);
    if (undergrowth) grove.understory();

    Levels tops, wood;
    const auto crown=tops.mesh.material({.name="Coastal hammock"},bark::crown(tops.mesh));
    const auto barked=wood.mesh.material({.name="Hardwood"},bark::trunk(wood.mesh,false));
    const auto palm=cover.palms.empty() ? barked :
                    wood.mesh.material({.name="Palm trunk"},bark::trunk(wood.mesh,true));
    const auto blades=wood.mesh.material({.name="Fronds and reeds",.roughness=leaf_map::leaf_roughness,
                                          .normalScale=leaf_map::normal_strength,.cutoff=leaf_map::cutoff,
                                          .doubleSided=true},leaf::Sheet<size>{}.finish(wood.mesh));
    for (auto& stand : grove.stands) {
        tops.add(stand.canopy,crown);
        wood.add(stand.trunks,barked);
        wood.add(stand.palms,palm);
        wood.add(stand.leaves,blades);
    }
    return {tops.finish(),wood.finish()};
}
} // namespace

float canopyShade(vec2 position) {
    static const Shade cover;
    return cover.sample(position);
}

Planting vegetation() { return plant<unsigned(leaf_map::edge)>(woodland::forest(),true); }
Planting vegetation(const woodland::Forest& cover) { return plant<unsigned(c::grove_pixels)>(cover,false); }
} // namespace world::detail
