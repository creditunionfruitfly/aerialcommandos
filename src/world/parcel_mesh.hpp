#pragma once
#include "neighborhood.hpp"
#include "parcel_material.hpp"
#include "parcel_shape.hpp"

namespace world::neighborhood {
using detail::Vertex,detail::horizontal,detail::up;
namespace shape=parcel_shape;

constexpr unsigned canopy=unsigned(cfg::canopy_sides), wood=unsigned(cfg::wood_sides);
constexpr unsigned trunkVertices=2*(wood+1), treeVertices=trunkVertices+3*canopy+2;
constexpr unsigned boxVertices=5*4, hipVertices=4*4+2*4+2*3;
static_assert(canopy>=5 && wood>=3);

inline unsigned capacity(Kind kind) {
    return kind==Kind::crown ? treeVertices : kind==Kind::flat ? 2*boxVertices : hipVertices;
}

// Emit the same topology when the pool is created and each time a sector
// moves. Only the first pass writes indices. A house has a separate normal
// per roof plane and a continuous ridge, the tree has smooth radial rings.
struct Mesh {
    std::vector<Vertex>& points;
    std::vector<std::uint32_t>* indices=nullptr;
    unsigned next() const { return unsigned(points.size()); }
    void face(unsigned a,unsigned b,unsigned c) {
        if (indices) indices->insert(indices->end(),{a,b,c});
    }

    void plane(Finish finish,vec3 a,vec3 b,vec3 c,vec3 d,vec3 tint,
               float foot=1.f,float ridge=1.f) {
        const auto along=glm::normalize(b-a);
        const auto normal=glm::normalize(glm::cross(along,d-a));
        const float inset=.5f*(1-ridge);
        const auto start=next();
        const auto put=[&](vec3 p,float u,float v,vec3 color) {
            points.push_back({p,normal,texcoord(finish,{u,v}),{along,1},{color,1}});
        };
        put(a,0,0,tint*foot);
        put(b,1,0,tint*foot);
        put(c,1-inset,1,tint);
        face(start,start+1,start+2);
        if (ridge>0) {
            put(d,inset,1,tint);
            face(start,start+2,start+3);
        }
    }

    void building(const Parcel& parcel,const Site& site,float sun) {
        namespace k=shape;
        const bool shop=parcel.kind==Kind::flat;
        const bool upper=!shop && sun<k::upper_fraction;
        const float height=site.size*(shop ? std::lerp(k::shop_min_m,k::shop_max_m,sun) :
                                      upper ? k::house_m.z : std::lerp(k::house_m.x,k::house_m.y,sun));
        const auto roof=site.base+up*height;
        const auto x=horizontal(parcel.north ? site.across : site.along);
        const auto z=horizontal(parcel.north ? -site.along : site.across);
        const auto a=roof-x-z,b=roof-x+z,c=roof+x+z,d=roof+x-z;
        const auto depth=up*(height+k::footing_m);
        const auto wallTint=glm::mix(paint::sage,paint::shell,sun)*site.tint;
        const auto wall=shop ? Finish::warehouse : upper ? Finish::duplex : Finish::cottage;
        const auto end=shop ? Finish::storefront : upper ? Finish::duplex : Finish::garage;
        const auto flankFinish=shop || upper ? wall : Finish::shutters;
        plane(flankFinish,a-depth,b-depth,b,a,wallTint,k::base);
        plane(end,b-depth,c-depth,c,b,wallTint,k::base);
        plane(flankFinish,c-depth,d-depth,d,c,wallTint,k::base);
        plane(wall,d-depth,a-depth,a,d,wallTint,k::base);

        if (shop) {
            const auto white=glm::clamp(paint::white+parcel.variation,vec3(0),vec3(1))*site.tint;
            plane(Finish::white,a,b,c,d,white);
            const auto base=roof+(x-z)*k::plant_shift;
            const auto u=x*k::plant_size.x,v=z*k::plant_size.z;
            const auto h=up*(k::plant_size.y*site.size);
            const std::array corners{base-u-v,base-u+v,base+u+v,base+u-v};
            for (unsigned i=0;i<corners.size();++i) {
                const auto p=corners[i],q=corners[(i+1)%corners.size()];
                plane(Finish::grille,p,q,q+h,p+h,paint::slate,k::shade);
            }
            plane(Finish::vent,base-u-v+h,base-u+v+h,base+u+v+h,base+u-v+h,white);
            return;
        }

        const auto rise=site.size*std::min(k::max_rise_m,k::pitch*std::min(glm::length(x),glm::length(z)));
        const auto left=roof-x*k::ridge+up*rise,right=roof+x*k::ridge+up*rise;
        const bool tile=parcel.kind==Kind::tile;
        const auto skin=tile ? Finish::clay : upper ? Finish::metal : Finish::shingle;
        const auto tint=(tile ? paint::gable : paint::slate)*(1+parcel.variation)*site.tint;
        plane(skin,a,b,left,left,tint,k::soffit,0);
        plane(skin,b,c,right,left,tint,k::soffit,k::ridge);
        plane(skin,c,d,right,right,tint,k::soffit,0);
        plane(skin,d,a,left,right,tint,k::soffit,k::ridge);
    }

    void tree(const Parcel& parcel,const Site& site,float sun) {
        namespace k=shape;
        const auto radius=site.along.x*std::sqrt(site.size);
        const auto height=std::min(radius*std::lerp(k::oak.x,k::oak.y,sun),k::tree_cap_m);
        const auto angle=detail::turn*sun;
        const auto sides=[&](unsigned start,unsigned i) {
            const auto v=start+i*2;
            face(v,v+2,v+3);
            face(v,v+3,v+1);
        };
        const auto stem=next();
        const auto h=up*height;
        const auto depth=up*k::footing_m;
        for (unsigned i=0;i<=wood;++i) {
            const auto d=detail::circle(angle-detail::turn*float(i%wood)/float(wood));
            const auto normal=horizontal(d);
            const auto tangent=glm::vec4(d.y,0,-d.x,1);
            const auto width=normal*radius*k::bole;
            const auto top=site.base+h*k::wood_rise+width*k::taper;
            const auto u=float(i)/float(wood);
            points.push_back({site.base+width-depth,normal,texcoord(Finish::bark,{u,0}),
                              tangent,{paint::timber*k::shade,1}});
            points.push_back({top,normal,texcoord(Finish::bark,{u,1}),tangent,{paint::timber,1}});
            if (i<wood) sides(stem,i);
        }
        const auto swatch=Finish(unsigned(Finish::oak)+unsigned(sun*3));
        const auto tint=glm::mix(paint::leaf,paint::pine,sun)*(1+parcel.variation)*site.tint;
        // Stagger three rings to keep the profile round on a bank.
        // Top and bottom project into the leaf map around the crown.
        const auto first=next(), low=first+3*canopy, high=low+1;
        const vec3 lift{k::branch.y,k::oak.z,k::branch.z};
        const vec3 values{k::shade,k::soffit,1};
        for (int layer=0;layer<3;++layer) {
            const auto row=first+unsigned(layer)*canopy;
            for (unsigned i=0;i<canopy;++i) {
                const auto d=detail::circle(angle+k::bend[layer]-detail::turn*float(i)/float(canopy));
                const auto noise=detail::noise(int(row+i-first),int(parcel.center.y));
                const auto n=horizontal(d);
                const auto reach=radius*k::profile[layer]*(1+k::skirt*noise);
                const auto pos=site.base+n*reach+h*(lift[layer]+k::jitter*noise);
                const auto uv=vec2(.5f)+d*k::leaf_ring[layer];
                const auto normal=glm::normalize(n+up*(k::profile.z*float(layer-1)));
                const auto tangent=glm::vec4(d.y,0,-d.x,1);
                points.push_back({pos,normal,texcoord(swatch,uv),tangent,{tint*values[layer],1}});
                const auto v=row+i,w=row+(i+1)%canopy;
                if (!layer) face(v,low,w);
                if (layer==2) face(v,w,high);
                else if (k::bend[layer+1]<k::bend[layer]) {
                    // Follow the twist with the shorter diagonal so the
                    // lower branch tips never fold through the next ring.
                    face(v,w,v+canopy);
                    face(w,w+canopy,v+canopy);
                } else {
                    face(v,w,w+canopy);
                    face(v,w+canopy,v+canopy);
                }
            }
        }
        points.push_back({site.base+h*k::branch.x,-up,texcoord(swatch,vec2(.5f)),{1,0,0,1},{tint*k::base,1}});
        points.push_back({site.base+h,up,texcoord(swatch,vec2(.5f)),{1,0,0,1},{tint,1}});
    }

    void add(const Parcel& parcel,const Site& site) {
        const auto variety=detail::noise(int(site.base.x),int(site.base.z))+.5f;
        if (parcel.kind==Kind::crown) tree(parcel,site,variety);
        else building(parcel,site,variety);
    }
};
} // namespace world::neighborhood
