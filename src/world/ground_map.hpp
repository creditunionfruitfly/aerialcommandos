#pragma once
#include "ground_detail.hpp"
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

// Aperiodic spacing within one wrap. The contrast map represents small
// surfaces, not infrastructure, places or approaches on the flight chart.
inline void developed(std::vector<std::uint8_t>& rgba) {
    detail::Random random{std::uint32_t(d::seed)};
    const auto put=[&](int x,int y,float value) {
        const int i=x&(width-1), j=y&(width-1);
        rgba[4*(j*width+i)+3]=byte(value);
    };
    const auto band=[&](int line,int axis) {
        const float r=detail::noise(line%cells,axis);
        return line*block+int(2*d::jitter_px*r);
    };
    for (int j=0;j<cells;++j) {
        const int first=band(j,1), last=band(j+1,1);
        const auto offset=int(detail::noise(j,2)*block);
        const int cross=random.unit()<d::arterial ? int(d::lane_px.z) : int(d::lane_px.y);
        for (int i=0;i<cells;++i) {
            const int left=band(i,0)+offset, right=band(i+1,0)+offset;
            const int street=random.unit()<d::arterial ? int(d::lane_px.y) : int(d::lane_px.x);
            const float lane=random.range(d::pavement.x,d::pavement.y);
            for (int y=first;y<last;++y) {
                for (int x=left;x<right;++x) {
                    const int setback=std::min(y-first-cross,x-left-street);
                    if (setback<=0) put(x,y,setback==0 ? d::pavement.z : lane);
                }
            }
            const bool large=random.unit()<d::commercial;
            const int pitch=int(random.range(d::lot_px.x,d::lot_px.y))*(large ? 2 : 1);
            const int rows=std::max(1,(last-first-cross)/int(large ? d::lot_px.z*2 : d::lot_px.z));
            const int count=std::max(1,(right-left-street)/pitch);
            const int sx=left+street+1, sy=first+cross+1;
            for (int z=0;z<rows;++z) {
                for (int a=0;a<count;++a) {
                    if (random.unit()<d::open_space) continue;
                    const int x0=sx+(right-sx)*a/count, x1=sx+(right-sx)*(a+1)/count;
                    const int y0=sy+(last-sy)*z/rows, y1=sy+(last-sy)*(z+1)/rows;
                    const int mx=std::max(1,int((x1-x0)*random.range(d::inset_min,d::inset_max)));
                    const int my=std::max(1,int((y1-y0)*random.range(d::inset_min,d::inset_max)));
                    const float top=random.range(d::roof.x,d::roof.y);
                    const float shade=random.range(d::shade.x,d::shade.y);
                    const int eave=large ? int(d::shade.z) : 1;
                    for (int y=y0+my;y<y1-my+eave;++y) {
                        for (int x=x0+mx-eave;x<x1-mx;++x) {
                            const bool side=x<x0+mx || y>=y1-my;
                            const float tint=x<(x0+x1)/2 ? top : top*d::roof.z;
                            put(x,y,side ? shade : tint);
                        }
                    }
                }
            }
        }
    }
}

// One RGBA map. RGB carries multiscale organic detail. Alpha is signed
// parcel contrast about the middle value, never surface transparency.
inline std::vector<std::uint8_t> texture() {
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
    developed(rgba);
    return rgba;
}
} // namespace field
} // namespace world::cover
