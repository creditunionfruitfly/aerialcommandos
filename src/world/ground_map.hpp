#pragma once
#include "ground_detail.hpp"
#include "parcel_layout.hpp"
#include "scatter.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <vector>

// Projected material, shared by every terrain ring. Its neutral mottling is
// also the color map seen by ray tracing. Raster surfaces can resolve more
// of the light and shade characteristic of roofs on developed ground only.
namespace world::cover {
namespace field {
namespace d = ground_detail;
inline constexpr int width=int(d::pixels);
inline constexpr int block=int(d::block_px);
static_assert(std::has_single_bit(unsigned(width)) && width%block==0);
inline constexpr int cells=width/block;
static_assert(block>2*int(d::jitter_px)+int(d::lane_px.z)+int(d::lot_px.x));

inline std::uint8_t byte(float f) {
    return static_cast<std::uint8_t>(std::clamp(f,0.f,1.f)*255.f+.5f);
}

// Value noise on a torus. The samples across either edge use exactly the
// same cell as their neighbours on the opposite edge.
template<int Pitch>
struct Noise {
    static constexpr int count=width/Pitch;
    static_assert(std::has_single_bit(unsigned(Pitch)) && width%Pitch==0);
    std::vector<float> samples;
    std::array<float,Pitch> eased{};

    Noise() : samples(count*count) {
        for (int j=0;j<count;++j)
            for (int i=0;i<count;++i)
                samples[j*count+i]=detail::noise(i,j);
        for (int k=0;k<Pitch;++k) {
            const float t=(float(k)+.5f)/float(Pitch);
            eased[k]=t*t*(3.f-2.f*t);
        }
    }

    float operator()(unsigned x,unsigned y) const {
        const auto i=x/Pitch, j=y/Pitch;
        const float u=eased[x%Pitch], v=eased[y%Pitch];
        const auto row=[&](unsigned z) {
            const auto index=(z%count)*count;
            return (1-u)*samples[index+i]+u*samples[index+(i+1)%count];
        };
        return (1-v)*row(j)+v*row(j+1);
    }
};

// Retain the same locations for low flights. Coordinates are pixel
// centres in the repeating material before projection into metres.
enum class Kind { tile, shingle, flat, crown };
struct Parcel {
    glm::vec2 center{0}, radius{0};
    float variation;
    Kind kind;
    bool north;
};
using Plan=std::vector<Parcel>;

// A material-scale impression of built cover. The green channel retains
// the organic grain, red and blue carry small chroma differences, and the
// alpha channel modulates light and shadow on developed land only.
struct Parcels {
    using Paint=glm::vec3;
    std::vector<std::uint8_t>& pixels;
    Plan* plan = nullptr;
    detail::Random random{std::uint32_t(d::seed)};

    static int index(int x,int y) { return 4*((y&(width-1))*width+(x&(width-1))); }
    void ink(int x,int y,Paint paint,float light=0) {
        const int i=index(x,y);
        const float base=float(pixels[i+1])/255.f;
        paint+=d::balance;
        pixels[i]=byte(base+paint.y);
        pixels[i+2]=byte(base+paint.z);
        pixels[i+3]=byte(paint.x+light);
    }
    void fill(int left,int top,int right,int bottom,Paint paint) {
        for (int y=top;y<bottom;++y)
            for (int x=left;x<right;++x) ink(x,y,paint);
    }
    static int band(int line,int axis) {
        const float r=detail::noise(line%cells,axis);
        return line*block+int(2*d::jitter_px*r);
    }
    // The morning light comes from the east. The crowns have an irregular
    // silhouette and cast their shadows toward the west and slightly south.
    Parcel crown(int x,int y) {
        const int r=int(random.range(d::crown_px.x,d::crown_px.y));
        const int shift=int(float(r)*d::crown_px.z);
        const float tone=random.range(-d::leaf_light.x,d::leaf_light.x);
        const float inverse=1.f/float(r);
        for (int v=-r;v<=r;++v) {
            for (int u=-r;u<=r;++u) {
                const auto edge=float(u*u+v*v)*inverse*inverse;
                const float noise=detail::noise(x+u,y+v);
                if (edge>1+noise*d::leaf_light.z) continue;
                ink(x+u-shift,y+v+1,d::shadow);
                ink(x+u,y+v,d::leaf,tone+d::leaf_light.y*(float(u)*inverse-edge+noise));
            }
        }
        return {glm::vec2(x,y)+.5f,glm::vec2(float(r)),tone,Kind::crown,false};
    }
    void lane(int left,int top,int right,int bottom,int across,int down) {
        const bool main=across>=int(d::lane_px.z);
        const int dash=int(d::stripe_px.x);
        const float worn=random.range(-d::wear,d::wear);
        for (int y=top;y<bottom;++y) {
            for (int x=left;x<right;++x) {
                const int u=x-left,v=y-top;
                if (v>=across && u>=down) {
                    if (v==across || u==down || x==right-1 || y==bottom-1) ink(x,y,d::walk);
                    continue;
                }
                const bool line=(main && v==across/2 && u>down && (u%dash)<dash/2) ||
                                (down>int(d::lane_px.x) && u==down/2 && v>across && v%dash<dash/2);
                const bool stop=main && v==across+1 && u<down;
                if (line || stop) ink(x,y,d::stripe);
                else ink(x,y,d::pavement,worn+d::weather.y*detail::noise(x,y));
            }
        }
    }
    void roof(int left,int top,int right,int bottom,bool large) {
        const int shade=int(random.range(d::shadow_px.x,large?d::shadow_px.z:d::shadow_px.y));
        const int depth=std::max(1,int(shade*d::shadow_south));
        fill(left-shade,top+depth,right-shade,bottom+depth,d::shadow);
        // One age for the entire roof. A narrow bright lip and service
        // units break up larger, flat roofs. Smaller roofs have hip ends.
        const auto topcoat=large ? d::white : (random.unit()<d::tile_share ? d::tile : d::shingle);
        const float age=random.range(-d::age.x,large?d::age.y:d::age.z);
        const auto pitch=d::slope;
        const bool north=random.unit()<.5f;
        if (plan) {
            const auto radius=glm::vec2(right-left,bottom-top)*.5f;
            const auto kind=large ? Kind::flat : (topcoat==d::tile ? Kind::tile : Kind::shingle);
            plan->push_back({glm::vec2(left,top)+radius,radius,age,kind,north});
        }
        const int ridge=left+(right-left)/2;
        const int ridgeY=top+(bottom-top)/2;
        for (int y=top;y<bottom;++y) {
            for (int x=left;x<right;++x) {
                const int gable=std::min(y-top,bottom-1-y);
                const int edge=std::min(x-left,right-1-x);
                const auto side=(north ? 2*gable<edge : gable<2*edge) ?
                    (y<ridgeY ? -pitch.y : pitch.y) : (x<ridge ? pitch.x : pitch.z);
                const auto light=large ? (edge==0||gable==0 ? d::coping : 0.f) : side;
                const auto joint=large && (y-top)%int(d::weather_px)==0 ? d::roof_joint : 0.f;
                ink(x,y,topcoat,age+light-joint+d::weather.x*detail::noise(x,y));
            }
        }
        if (large) {
            const int pitchX=int(d::plant_px);
            for (int y=top+pitchX;y<bottom-2;y+=pitchX)
                for (int x=left+pitchX;x<right-2;x+=pitchX) {
                    if (random.unit()>d::equipment) continue;
                    const auto span=int(random.range(d::unit_px.x,d::unit_px.y));
                    fill(x-1,y+1,x+span-1,y+2,d::diverter);
                    fill(x,y,x+span,y+1,d::vent);
                    ink(x,y,d::walk);
                }
        }
    }
    void lot(int x,int y,int end,int last,bool large,bool north) {
        const int w=end-x,h=last-y;
        const int mx=std::max(1,int(w*random.range(d::inset_min,d::inset_max)));
        const int my=std::max(1,int(h*random.range(d::inset_min,d::inset_max)));
        const int px=x+mx,py=y+my;
        const auto plant=[&]() {
            return int(random.range(float(x),float(end)));
        };
        const bool open=random.unit()<d::open_space;
        if (large && !open) {
            const int longSide=std::max(w,h);
            for (int b=y;b<last;++b)
                for (int a=x;a<end;++a)
                    ink(a,b,d::concrete,(a-x+b-y)*d::weather.z/float(longSide));
            // Pale parking bays, broken by shade trees on the verge.
            for (int a=x;a<end-1;a+=int(d::stripe_px.y)) {
                const int stop=north ? y : last-1;
                const int sign=north ? 1 : -1;
                const bool parked=random.unit()<d::loaded_bay;
                for (int v=0;v<std::min(my-1,int(d::unit_px.y));++v) {
                    ink(a,stop+sign*v,d::walk);
                    if (parked) ink(a+1,stop+sign*v,v==0 ? d::diverter : d::van);
                }
            }
        } else {
            auto grass=d::lawn;
            grass.x+=random.range(-d::yard,d::yard);
            fill(x,y,end,last,grass);
            if (!open) fill(px,y+(north?0:h-my),px+int(d::stripe_px.z),north?py:last,d::walk);
        }
        if (!open) {
            roof(px,py,end-mx,last-my,large);
            if (!large && my>1 && random.unit()<d::wing) {
                const int w0=x+(end-x)/2;
                const int front=north ? y+1 : last-my-1;
                const int rear=north ? py+1 : last-1;
                fill(w0-1,front,w0,rear,d::shadow);
                fill(w0,front,end-mx,rear,d::shingle);
                fill(end-mx-1,front,end-mx,rear,d::walk);
            }
        }
        const auto limit=open ? d::trees.z : (large ? d::trees.x : d::trees.y);
        const int trees=int(random.range(1,limit+1.f));
        Parcel largest{};
        for (int k=0;k<trees;++k) {
            const int u=plant();
            const int inset=int(random.unit()*h*d::tree_band);
            const int edge=random.unit()<.5f ? y+inset : last-1-inset;
            const int v=open ? int(random.range(float(y),float(last))) : edge;
            const auto tree=crown(u,v);
            if (!plan || tree.radius.x<=largest.radius.x) continue;
            // Raise only the largest tree clear of the walls on each
            // lot. Keep the rest in the distant canopy below it.
            const auto margin=parcel_layout::stem_margin_px;
            const auto p=tree.center;
            if (open || p.x<px-margin || p.x>end-mx+margin || p.y<py-margin || p.y>last-my+margin)
                largest=tree;
        }
        if (plan && largest.radius.x>0) plan->push_back(largest);
    }
    void paint() {
        for (int j=0;j<cells;++j) {
            const int first=band(j,1), last=band(j+1,1);
            const int offset=int(detail::noise(j/int(d::runs),2)*block);
            const int cross=random.unit()<d::arterial ? int(d::lane_px.z) : int(d::lane_px.y);
            for (int i=0;i<cells;++i) {
                const int left=band(i,0)+offset, right=band(i+1,0)+offset;
                const int street=random.unit()<d::arterial ? int(d::lane_px.y) : int(d::lane_px.x);
                lane(left,first,right,last,cross,street);
                const bool large=random.unit()<d::commercial;
                const int pitch=int(random.range(d::lot_px.x,d::lot_px.y))*(large ? 2 : 1);
                const int sx=left+street+1,sy=first+cross+1,ex=right-1,ey=last-1;
                const int rows=std::max(1,(ey-sy)/int(large ? d::lot_px.z*2 : d::lot_px.z));
                const int count=std::max(1,(ex-sx)/pitch);
                for (int z=0;z<rows;++z)
                    for (int a=0;a<count;++a)
                        lot(sx+(ex-sx)*a/count,sy+(ey-sy)*z/rows,
                            sx+(ex-sx)*(a+1)/count,sy+(ey-sy)*(z+1)/rows,large,z*2<rows);
            }
        }
    }
};

// One RGBA map. RGB carries multiscale organic detail. Alpha is signed
// parcel contrast about the middle value, never surface transparency.
inline std::vector<std::uint8_t> texture(Plan* plan=nullptr) {
    std::vector<std::uint8_t> rgba;
    rgba.reserve(std::size_t(width)*width*6);
    rgba.resize(std::size_t(width)*width*4);
    const Noise<int(d::pitch_px.x)> groves;
    const Noise<int(d::pitch_px.y)> crowns;
    const Noise<int(d::pitch_px.z)> blades;
    for (int z=0; z<width; ++z) {
        for (int x=0; x<width; ++x) {
            const auto i=(z*width+x)*4;
            const auto diagonal=(x+z)&(width-1);
            const auto grain=detail::noise(x,z);
            const auto grove=groves(diagonal,z);
            const auto canopy=crowns(z,x);
            const auto leaves=blades(x,z);
            const float light=d::mean+d::variation.x*grove+d::variation.y*canopy
                             +d::variation.z*leaves+d::grain*grain;
            rgba[i]=byte(light+grove*d::warmth);
            rgba[i+1]=byte(light);
            rgba[i+2]=byte(light-grove*d::warmth);
            rgba[i+3]=byte(.5f+d::yard*canopy);
        }
    }
    if (plan) plan->clear();
    Parcels{rgba,plan}.paint();
    return rgba;
}
} // namespace field
} // namespace world::cover
