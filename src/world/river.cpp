#include "shoretrees.hpp"
#include "river_paving.hpp"
#include "streets.hpp"
#include "materials.hpp"

namespace world::detail {
namespace {
namespace h = tampa::river;
namespace g = river_grid;
namespace path = river_paving;
namespace trees = river_trees;
#include "river_colors.inc"
static_assert(std::size(palette)==16);

// Split a block around its middle only where the finer samples change the
// grade. Both neighbours make the identical decision on their shared edge.
void relief(Batch& land) {
    constexpr unsigned side = h::side;
    auto& points = land.mesh.vertices;
    points.reserve(side*side);
    land.mesh.indices.reserve(3*side*side);
    for (unsigned z=0; z<side; ++z) {
        for (unsigned x=0; x<side; ++x) {
            const auto at = h::position(x,z);
            const auto p = horizontal(at,h::level(x,z));
            const auto left = x ? x-1 : x, right = std::min(x+1,side-1);
            const auto first = z ? z-1 : z, last = std::min(z+1,side-1);
            const auto sx=(h::level(right,z)-h::level(left,z))/(float(right-left)*g::step_m);
            const auto sz=(h::level(x,last)-h::level(x,first))/(float(last-first)*g::step_m);
            const auto normal=glm::normalize(vec3(-sx,1,-sz));
            const auto tangent=glm::normalize(vec3(1,sx,0));
            const auto uv=(vec2(x,z)+.5f)/float(side);
            const auto light = 1.f-g::shade_gain*(.5f+noise(int(x),int(z)));
            points.push_back({p,normal,uv,{tangent,-1},{light,light,light,1}});
        }
    }
    // Stamp soft canopy occlusion in the fixed district mesh. A local
    // neighbourhood per stem keeps the bake independent of frame time.
    const auto shade=[&](vec3 root,float radius) {
        const auto point=xz(root);
        const auto nearCell=glm::ivec2(glm::round((point-h::corner)/g::step_m));
        const auto footprint=std::max(g::step_m,radius*canopy::occlusion_spread);
        const auto range=int(std::ceil(footprint/g::step_m));
        for(int j=std::max(0,nearCell.y-range);j<=std::min(int(side)-1,nearCell.y+range);++j) {
            for(int i=std::max(0,nearCell.x-range);i<=std::min(int(side)-1,nearCell.x+range);++i) {
                auto& v=points[unsigned(j)*side+unsigned(i)];
                const auto offset=xz(v.position)-point;
                const auto w=std::max(0.f,1.f-glm::dot(offset,offset)/(footprint*footprint));
                const auto cap=1.f-w*canopy::occlusion_strength;
                v.color=vec4(glm::min(vec3(v.color),vec3(cap)),1);
            }
        }
    };
    for (const auto& plant : h::gardens().trees) shade(plant.base,plant.radius);
    for (const auto& palm : h::gardens().palms) shade(palm.crown(),fronds::frond_m);
    const auto split = [&](unsigned a,unsigned b) {
        const auto m=(a+b)/2;
        const auto x=m%side, z=m/side;
        if (x==side-2 || z==side-2) return true;
        const auto y=(points[a].position.y+points[b].position.y)*.5f;
        return std::abs(points[m].position.y-y)>g::cell_cut_m;
    };
    for (unsigned z=0; z+1<side; z+=2) {
        for (unsigned x=0; x+1<side; x+=2) {
            if (x==side-2 || z==side-2) {
                for (unsigned j=z; j<std::min(side-1,z+2); ++j)
                    for (unsigned i=x; i<std::min(side-1,x+2); ++i) {
                        const auto a=j*side+i;
                        land.face(a,a+side,a+side+1);
                        land.face(a,a+side+1,a+1);
                    }
                continue;
            }
            const auto a=z*side+x;
            const std::array circle{a,a+2*side,a+2*side+2,a+2,a};
            std::array<bool,4> divide;
            bool fan=split(circle[0],circle[2]);
            for (unsigned k=0;k<4;++k) {
                divide[k]=split(circle[k],circle[k+1]);
                fan |= divide[k];
            }
            if (!fan) {
                land.face(a,circle[1],circle[2]);
                land.face(a,circle[2],circle[3]);
            } else {
                const auto middle=a+side+1;
                for (unsigned k=0;k<4;++k) {
                    const auto u=circle[k], v=circle[k+1];
                    if (divide[k]) {
                        land.face(middle,u,(u+v)/2);
                        land.face(middle,(u+v)/2,v);
                    } else land.face(middle,u,v);
                }
            }
        }
    }
}

MeshBuilder::Maps colorMap(MeshBuilder& builder) {
    using namespace engine::render;
    constexpr auto scale=unsigned(g::color_scale);
    constexpr auto side=h::side*scale;
    static_assert(std::has_single_bit(side));
    Texture colors{"Hillsborough ground",side,side,std::bit_width(side),Format::srgb8,{}};
    colors.bytes.reserve(side*side*6);
    for (unsigned z=0; z<side; ++z) {
        for (unsigned x=0; x<side; ++x) {
            const auto q=h::cell(x/scale,z/scale);
            const auto p=h::corner + (vec2(x,z)+.5f)*g::step_m/float(scale)-vec2(.5f*g::step_m);
            const auto mixed=bank::field(p/trees::noise_m);
            const auto edge=glm::smoothstep(0.f,g::edge_m,h::margin(p));
            vec3 c=glm::sqrt(g::water_ink);
            if (!q.wet()) {
                const auto grain=1.f + g::shade_gain*noise(int(x),int(z));
                c=glm::mix(glm::sqrt(g::soil_ink),palette[q.tone()]*(g::color_gain*grain/255.f),edge);
                float lawn=0;
                for (const auto& patch : h::groves) {
                    const auto delta=p-vec2(patch);
                    const auto outer=patch.z+mixed*trees::jitter_m+trees::park_m;
                    const auto d=glm::dot(delta,delta);
                    if (d<outer*outer)
                        lawn=std::max(lawn,1-glm::smoothstep(trees::ecotone,1.f,std::sqrt(d)/outer));
                }
                const auto grass=glm::mix(trees::grass,trees::sward,.5f+mixed);
                c=glm::mix(c,glm::sqrt(grass*grain),lawn*trees::lawn_mix);
            }
            colors.bytes.insert(colors.bytes.end(),{channel(c.x),channel(c.y),channel(c.z),255});
        }
    }
    finishLevels(colors);
    return {.albedo=builder.texture(std::move(colors))};
}

namespace r = riverfront;
using h::Frame;

void box(Batch& batch, const Frame& frame, vec3 center, vec3 size, vec3 color) {
    const auto start=batch.next();
    batch.box(center,size,color);
    const glm::mat3 basis(frame.across,up,frame.along);
    for (auto i=start;i<batch.next();++i) {
        auto& vertex=batch.mesh.vertices[i];
        vertex.position=frame.center + basis*vertex.position;
        vertex.normal=basis*vertex.normal;
        vertex.tangent=vec4(basis*vec3(vertex.tangent),vertex.tangent.w);
    }
}

void strip(Batch& batch,const Frame& a,const Frame& b,float center,float width,float y,float depth,vec3 color) {
    const auto left=center-width*.5f,right=center+width*.5f;
    batch.quad(a.at(left,y),b.at(left,y),b.at(right,y),a.at(right,y),color);
    batch.quad(a.at(right,y),b.at(right,y),b.at(right,y-depth),a.at(right,y-depth),color);
    batch.quad(a.at(left,y-depth),b.at(left,y-depth),b.at(left,y),a.at(left,y),color);
    batch.quad(a.at(right,y-depth),b.at(right,y-depth),b.at(left,y-depth),a.at(left,y-depth),color);
}

void pave(Batch& road,const Frame& a,const Frame& b,float center,float width,float u,float v) {
    const auto left=center-.5f*width,right=center+.5f*width;
    const auto i=road.next();
    road.quad(a.at(left,0),b.at(left,0),b.at(right,0),a.at(right,0),vec3(1));
    road.mesh.vertices[i].uv={0,u};
    road.mesh.vertices[i+1].uv={0,v};
    road.mesh.vertices[i+2].uv={1,v};
    road.mesh.vertices[i+3].uv={1,u};
}

void streets(Batch& localStreets,Batch& motorway) {
    for (const auto& road:urban::aisles) {
        auto& batch=road.width>=r::arterial_m ? motorway : localStreets;
        const auto length=glm::distance(road.from(),road.to());
        const auto n=unsigned(std::ceil(length/path::lane_pitch_m));
        const auto along=(road.to()-road.from())/length;
        const vec2 right(along.y,-along.x);
        const auto strips=unsigned(std::ceil(road.width/path::strip_m));
        const auto stride=strips+1;
        const float bias=path::height_bias_m+(road.width>r::arterial_m ? r::road_rise_m : 0);
        // Reuse the complete cross section at each station. The road crown
        // falls away symmetrically, with a shared normal along the crest.
        bool previous=false;
        for (unsigned i=0;i<=n;++i) {
            const float t=float(i)/float(n);
            const auto p=glm::mix(road.from(),road.to(),t);
            const bool dry=h::surface(p)>0;
            const auto base=batch.next();
            for (unsigned j=0;j<stride;++j) {
                const float u=float(j)/float(strips);
                const auto at=p+right*((u-.5f)*road.width);
                const auto rise=path::crown_m*(1.f-std::abs(2*u-1));
                const auto slope=(2*u-1)*2*path::crown_m/road.width;
                const auto normal=glm::normalize(up+horizontal(right)*slope);
                const auto tangent=vec4(glm::normalize(horizontal(right,-slope)),-1);
                const auto vertex=horizontal(at,h::surface(at)+bias+rise);
                batch.mesh.vertices.push_back({vertex,normal,{u,t*length/r::repeat_m},tangent,vec4(1)});
                if (previous && dry && j) {
                    const auto q=base+j;
                    batch.face(q-stride-1,q-1,q);
                    batch.face(q-stride-1,q,q-stride);
                }
            }
            previous=dry;
        }
    }
}


// A raised court and a narrow edge around each building keep the ground
// legible below the canopy, without printing any address or property name.
void courtyards(Batch& stone) {
    constexpr std::array<vec2,5> corners{{{-1,1},{1,1},{1,-1},{-1,-1},{-1,1}}};
    for (const auto& building : urban::downtown()) {
        const auto& lot=building.lot;
        if (h::margin(lot.center)<g::edge_m) continue;
        const auto half=lot.size*.5f;
        const bool tower=lot.form!=urban::Form::block;
        const auto edge=half+(tower ? path::court_m : path::edge_m);
        const auto tint=tower ? path::limestone : path::slab;
        for (unsigned j=1;j<corners.size();++j) {
            const auto from=corners[j-1],to=corners[j];
            const auto steps=unsigned(std::ceil(glm::length((to-from)*edge)/path::lane_pitch_m));
            const auto sample=[&](unsigned i,vec2 size) {
                const auto loc=glm::mix(from,to,float(i)/float(steps))*size;
                auto p=building.at(loc,0);
                p.y=h::surface(xz(p))+path::apron_m;
                return p;
            };
            auto a=sample(0,edge),inner=sample(0,half-path::join_m);
            for (unsigned i=1;i<=steps;++i) {
                const auto b=sample(i,edge),next=sample(i,half-path::join_m);
                if (a.y>0 && b.y>0) {
                    stone.quad(a,b,next,inner,tint);
                    stone.quad(a,a-up*path::skirt_m,b-up*path::skirt_m,b,path::slate);
                }
                a=b; inner=next;
            }
        }
    }
}

void machinery(Batch& stone,Batch& steel,const Frame& q) {
    const auto hut=r::hut_m;
    const auto depth=q.center.y+g::bed_m;
    box(stone,q,{0,-.5f*depth,0},{hut.x,depth,hut.z},r::stone);
    box(stone,q,{0,0,0},{hut.x+r::apron_m,r::steel_m,hut.z+r::apron_m},r::stone);
    box(stone,q,{0,.5f*hut.y,0},hut,r::plaster);
    box(steel,q,{0,hut.y-.5f*r::window_m,0}, {hut.x+r::lip_m,r::window_m,hut.z+r::lip_m},r::glass);
    const float x=.5f*hut.x+r::apron_m, z=.5f*hut.z+r::apron_m;
    const auto top=q.at(0,hut.y+r::roof_m);
    const auto pitch=1.f-r::lip_m/(2*std::max(x,z));
    for (float sign : {-1.f,1.f}) {
        const auto a=q.at(x*sign,hut.y,z*sign);
        const auto b=q.at(x*sign,hut.y,-z*sign);
        const auto c=q.at(-x*sign,hut.y,-z*sign);
        stone.quad(a,b,glm::mix(b,top,pitch),glm::mix(a,top,pitch),r::clay);
        stone.quad(b,c,glm::mix(c,top,pitch),glm::mix(b,top,pitch),r::clay);
    }
    box(stone,q,{0,hut.y+r::roof_m,0},vec3(r::lip_m),r::clay);
}

void spans(Batch& stone,Batch& steel,Batch& lanes,Batch& freeway) {
    for (const auto& plan : urban::crossings) {
        const h::Span span(plan);
        const auto half=.5f*(span.width-r::rail_m);
        span.pieces([&](const Frame& a,const Frame& b,float x) {
            const auto s=glm::dot(xz(a.center)-span.start,span.direction);
            const auto t=glm::dot(xz(b.center)-span.start,span.direction);
            pave(plan.decks==1 ? lanes : freeway,a,b,x,span.width,s/r::repeat_m,t/r::repeat_m);
            strip(stone,a,b,x,span.width,-r::lip_m,r::deck_m-r::lip_m,r::stone);
            for (float sign : {-1.f,1.f}) {
                const auto side=x+sign*half;
                strip(stone,a,b,side,r::rail_m,r::barrier_m,r::barrier_m+r::lip_m,r::plaster);
                strip(steel,a,b,side-sign*r::pillar_m,r::beam_m,-r::deck_m,r::steel_m,r::metal);
            }
        });
        for (unsigned i=1;i<span.bays;++i) {
            const auto q=span.support(i);
            const float bottom=-q.center.y-g::bed_m;
            const float top=-r::deck_m-r::cap_m;
            for(int j=0;j<plan.decks;++j) {
                const auto x=span.lane(j);
                box(stone,q,{x,(top+bottom)*.5f,0},{r::column_m,top-bottom,r::pillar_m},r::stone);
                box(stone,q,{x,top+r::cap_m*.5f,0},{span.width,r::cap_m,r::crosshead_m},r::edge_colors);
                if (top+q.center.y>r::wet_cap_m)
                    box(stone,q,{x,-q.center.y,0},{r::column_m+r::lip_m,2*r::wet_cap_m,r::pillar_m+r::lip_m},r::cut);
            }
        }
        if (plan.house) machinery(stone,steel,span.house());
    }
}

void shelter(Batch& fabric,Batch& steel,const h::Quay& q) {
    const float width=r::shelter_m*.5f;
    const auto length=glm::distance(q.start.center,q.end.center);
    const auto count=unsigned(std::ceil(length/r::pitch_y_m));
    const auto arch=[&](unsigned i,unsigned j) {
        const float theta=.5f*turn*float(i)/r::ribs;
        const float x=q.center()+width*std::cos(theta);
        const float y=r::height_m+r::arch_m*std::sin(theta);
        return glm::mix(q.start.at(x,y),q.end.at(x,y),float(j)/float(count));
    };
    for (unsigned j=0;j<=count;++j) {
        for (unsigned i=0;i<unsigned(r::ribs);++i) {
            const auto a=arch(i,j), b=arch(i+1,j);
            steel.rod(a,b,r::tube_m,r::tube_m,r::cream,int(r::tube_facets));
            if (j<count) fabric.quad(b,arch(i+1,j+1),arch(i,j+1),a,r::fabric);
        }
        for (const auto side : {0u,unsigned(r::ribs)}) {
            const auto cap=arch(side,j);
            steel.rod(cap-up*r::height_m,cap,r::tube_m,r::tube_m,r::cream,int(r::tube_facets));
        }
    }
}

void edgeway(Batch& stone,Batch& steel,Batch& fabric) {
    for (const auto& q : h::walks()) {
        const auto center=q.center();
        const auto outer=center-q.land*(q.width-r::curb_m)*.5f;
        const auto inner=center+q.land*q.width*.5f;
        strip(stone,q.start,q.end,center,q.width,0,r::walk_m+g::bed_m,r::edge_colors);
        strip(stone,q.start,q.end,outer,r::curb_m,r::lip_m,r::tide_m+r::lip_m,r::plaster);
        strip(steel,q.start,q.end,outer,r::grip_m,r::rim_m,r::grip_m,r::cream);
        const auto slope=[&](const Frame& f) {
            auto p=f.at(inner+q.land*r::apron_width_m,0);
            p.y=h::surface(xz(p))-r::foot_m;
            return p;
        };
        if (q.land>0)
            stone.quad(q.start.at(inner,0),q.end.at(inner,0),slope(q.end),slope(q.start),r::porch);
        else
            stone.quad(slope(q.start),slope(q.end),q.end.at(inner,0),q.start.at(inner,0),r::porch);
        const auto a=q.start.at(outer,0), b=q.end.at(outer,0);
        const auto posts=unsigned(std::ceil(glm::distance(a,b)/r::pitch_y_m));
        for (unsigned i=0;i<posts;++i) {
            const auto p=glm::mix(a,b,float(i)/float(posts));
            steel.rod(p,p+up*r::rim_m,r::grip_m,r::grip_m,r::cream,int(r::tube_facets));
        }
        if (q.covered) shelter(fabric,steel,q);
        else if (q.land>0) {
            const auto lamps=unsigned(std::ceil(glm::distance(a,b)/path::interval_m));
            const auto y=q.width*.5f-path::edge_m;
            for (unsigned i=0;i<lamps;++i) {
                const auto at=glm::mix(q.start.at(center+y,0),q.end.at(center+y,0),
                                       (float(i)+.5f)/float(lamps));
                const auto nearDeck=std::ranges::any_of(urban::crossings,[&](const auto& road) {
                    return road.approach().gap(xz(at))<path::edge_m;
                });
                if (nearDeck) continue;
                const auto top=at+up*path::lamp_m;
                steel.rod(at,top,path::pole_m,path::pole_m,r::metal,int(r::tube_facets));
                steel.rod(top,top+up*path::bulb_m,path::bulb_m,path::bulb_m,r::cream,int(r::tube_facets),true);
            }
        }
    }
}
} // namespace

Scene waterfront() {
    Batch land;
    relief(land);
    MeshBuilder builder;
    land.submit(builder,{.name="River district",.roughness=g::color_roughness},colorMap(builder));
    Batch roads,divided,stone,steel,fabric;
    stone.repeat=r::beam_pitch_m;
    streets(roads,divided);
    courtyards(stone);
    spans(stone,steel,roads,divided);
    edgeway(stone,steel,fabric);
    roads.submit(builder,{.name="Surface streets",.roughness=street_paint::road_rough},street::lanes(builder,false));
    divided.submit(builder,{.name="Freeway",.roughness=street_paint::frame_rough},street::lanes(builder,true));
    stone.submit(builder,{.name="Quay and spans",.roughness=r::stone_roughness},aggregate(builder,unsigned(r::grain),true));
    steel.submit(builder,{.name="Rail and girders",.roughness=r::metal_roughness,.metallic=r::metallic});
    fabric.submit(builder,{.name="Promenade canvas",.roughness=r::canvas_roughness,.doubleSided=true});
    return builder.finish();
}
} // namespace world::detail
