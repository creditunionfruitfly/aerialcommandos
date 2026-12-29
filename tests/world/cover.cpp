#include "world/ground_map.hpp"
#include "world/cover.hpp"
#include "chart_settings.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace world;
namespace d = ground_detail;
constexpr unsigned width=cover::field::width;

void projection() {
    // Texture phase must be independent of cover, height, recoloring or
    // arrival order at every surveyed anchor, including the farthest one.
    for (const auto& place:places()) {
        const auto at=projected(place.position,fort());
        const auto x=int(std::round(at.east)), y=int(std::round(at.north));
        Ground ground{0,0,{}};
        const auto first=cover::paint(ground,x,y);
        for (const auto kind:{11,31,41,90,24}) {
            const auto family=cover::classify(std::uint8_t(kind),0);
            ground={place.position.y,0,family.tint,family.layers};
            const auto sample=cover::paint(ground,x,y);
            if (sample.uv!=first.uv || sample.developed!=(kind==24?1.f:0.f))
                throw std::runtime_error("Cover change moved the map or exposed pavement off developed land");
        }
        // Moving the aircraft by one rebase never moves the material. A
        // double-precision trip through the same projected point recovers it.
        const auto origin=Projected{at.east-chart_settings::extent_m, at.north+chart_settings::extent_m};
        const auto restored=projected(local(at,origin,ground.elevation),origin);
        if (cover::paint(ground,int(std::round(restored.east)),int(std::round(restored.north))).uv!=first.uv)
            throw std::runtime_error("Map detail jumped after an origin change");
    }
}

void inspect(const std::vector<std::uint8_t>& rgba,unsigned channel) {
    constexpr auto step=unsigned(d::review_spacing_m/d::metres_per_pixel);
    static_assert(step>0 && width%step==0);
    constexpr auto side=width/step;
    std::vector<double> field(side*side);
    for (unsigned z=0;z<width;++z)
        for (unsigned x=0;x<width;++x)
            field[(z/step)*side+x/step]+=rgba[4*(z*width+x)+channel]/(255.*step*step);
    double sum=0,squared=0,inside=0,seam=0;
    for (unsigned row=0;row<side;++row) {
        for (unsigned col=0;col<side;++col) {
            const auto i=row*side+col;
            sum+=field[i];
            squared+=field[i]*field[i];
            if (col) inside+=std::abs(field[i]-field[i-1]);
            else seam+=std::abs(field[i]-field[i+side-1]);
            if (row) inside+=std::abs(field[i]-field[i-side]);
            else seam+=std::abs(field[i]-field[i+side*(side-1)]);
        }
    }
    const auto mean=sum/field.size();
    const auto deviation=std::sqrt(squared/field.size()-mean*mean);
    if (channel==3 && std::abs(mean-d::neutral)>1./255)
        throw std::runtime_error("Urban contrast biased the underlying survey");
    if (!(deviation>=d::min_contrast && inside>0 && seam*(side-1)<=d::wrap_ratio*inside))
        throw std::runtime_error("Detail flattened or a periodic seam appeared at flight scale");
    std::cout<<(channel==3 ? "Developed" : "Natural")<<" at "<<d::review_spacing_m<<" m, deviation "
             <<deviation<<", wrap/interior "<<seam*(side-1)/inside<<'\n';
}
} // namespace

int main() {
    projection();
    const auto map=world::cover::field::texture();
    if (map.size()!=4*width*width) throw std::runtime_error("Missing projected surface");
    inspect(map,1);
    inspect(map,3);
}
