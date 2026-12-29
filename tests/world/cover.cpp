#include "world/ground_map.hpp"
#include "world/cover.hpp"
#include "chart_settings.hpp"
#include "tile_encoding.hpp"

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
            ground={d::wet_taper_m,0,family.tint,family.layers};
            const auto sample=cover::paint(ground,x,y);
            if (sample.uv!=first.uv || sample.developed!=(kind==24?1.f:0.f))
                throw std::runtime_error("Cover change moved the map or exposed pavement off developed land");
        }
        const auto coord=glm::vec2(at.east,at.north);
        const auto photo=glm::sqrt(ground.tint/ground_palette::color_gain);
        const auto detail=cover::district(ground,at,photo,1,0,1);
        const auto base=cover::paint(ground,coord);
        if (detail.uv!=base.uv || detail.height!=base.height || detail.developed!=base.developed ||
            glm::distance(detail.tint,base.tint)>1e-6f)
            throw std::runtime_error("A district changed phase, grade or color at the same surveyed edge");
        ground.elevation=0;
        if (cover::paint(ground,coord).developed!=0)
            throw std::runtime_error("Development leaked under the shoreline");
        // 3DEP heights are encoded in signed decimetres. A whole dry
        // sample, even at minimum grade, must not lose neighborhood detail.
        ground.elevation=std::round(tile_encoding::min_height_m*tile_encoding::height_scale)/
                         tile_encoding::height_scale;
        if (cover::paint(ground,coord).developed!=1)
            throw std::runtime_error("Low dry neighborhoods lost their surface detail");
        ground.elevation=d::dry_taper_m*.5f;
        if (cover::paint(ground,coord).developed!=.5f)
            throw std::runtime_error("Coastal parcels stop abruptly");
        // Moving the aircraft by one rebase never moves the material. A
        // double-precision trip through the same projected point recovers it.
        const auto origin=Projected{at.east-chart_settings::extent_m, at.north+chart_settings::extent_m};
        const auto restored=projected(local(at,origin,ground.elevation),origin);
        if (cover::paint(ground,int(std::round(restored.east)),int(std::round(restored.north))).uv!=first.uv)
            throw std::runtime_error("Map detail jumped after an origin change");
    }
}

// Sample one complete projected wrap from every anchor. UV = (x+a*y,
// a*x-y) before warping. Check both axes and their diagonals.
double repetition(const std::vector<double>& field,unsigned side,double mean) {
    const auto scale=d::pixels*d::metres_per_pixel/(1+d::axis*d::axis);
    const auto read=[&](glm::vec2 position) {
        const auto uv=glm::fract(cover::paint(Ground{},position).uv)*float(side);
        return field[unsigned(uv.y)*side+unsigned(uv.x)]-mean;
    };
    double worst=0;
    const glm::vec2 east(1,d::axis), south(d::axis,-1);
    for (const auto axis : {east,south,east+south,east-south}) {
        double ab=0,aa=0,bb=0;
        for (const auto& place:places()) {
            const auto at=projected(place.position,fort());
            const glm::vec2 anchor(at.east,at.north);
            for (unsigned y=0;y<side;y+=2) {
                for (unsigned x=0;x<side;x+=2) {
                    const auto site=anchor+glm::vec2(x,y)*d::review_spacing_m;
                    const auto a=read(site), b=read(site+axis*scale);
                    ab+=a*b;
                    aa+=a*a;
                    bb+=b*b;
                }
            }
        }
        if (!(aa>0 && bb>0)) throw std::runtime_error("Empty cover at one projected wrap");
        worst=std::max(worst,std::abs(ab)/std::sqrt(aa*bb));
    }
    return worst;
}

// Compare source-like brightness contrast on a neutral, fully developed
// sample. Area average the 2 m pixels to the flight view, without the
// unrelated color differences already supplied by the terrain survey.
void developedLight(const std::vector<std::uint8_t>& rgba) {
    constexpr unsigned step=unsigned(d::review_spacing_m/d::metres_per_pixel), side=width/step;
    std::vector<double> wide(side*side);
    glm::dvec3 mean{};
    double sum=0, squares=0;
    for (unsigned z=0;z<width;++z)
        for (unsigned x=0;x<width;++x) {
            const auto i=4*(z*width+x);
            mean+=glm::dvec3(rgba[i],rgba[i+1],rgba[i+2]);
            const double shade=1.+(rgba[i+3]/255.-d::neutral)*d::contrast;
            const double brightness=std::sqrt(std::max(0.,shade));
            wide[(z/step)*side+x/step]+=brightness/(step*step);
            sum+=brightness;
            squares+=brightness*brightness;
        }
    mean/=255.*width*width;
    const auto drift=glm::abs(mean-glm::dvec3(d::reference_rgb));
    if (std::max({drift.r,drift.g,drift.b})>1./255)
        throw std::runtime_error("Map changed the mean aerial color");
    const auto avg=sum/(width*width);
    double variance=0;
    for (const auto light:wide) variance+=(light-avg)*(light-avg);
    double distant=0;
    static_assert(side%2==0);
    for (unsigned z=0;z<side;z+=2)
        for (unsigned x=0;x<side;x+=2) {
            const auto i=z*side+x;
            const auto light=(wide[i]+wide[i+1]+wide[i+side]+wide[i+side+1])*.25;
            distant+=(light-avg)*(light-avg);
        }
    const auto far=std::sqrt(4*distant/wide.size())/avg;
    const auto local=std::sqrt(squares/(width*width)-avg*avg)/avg;
    const auto flight=std::sqrt(variance/wide.size())/avg;
    std::cout<<"Developed brightness variation at "<<d::metres_per_pixel<<" m "<<local<<", at "
             <<d::review_spacing_m<<" m "<<flight<<", at "<<2*d::review_spacing_m<<" m "<<far<<'\n';
    if (!(local>=d::relative_low.x && local<=d::relative_high.x &&
          flight>=d::relative_low.y && flight<=d::relative_high.y &&
          far>=d::relative_low.z && far<=d::relative_high.z))
        throw std::runtime_error("Developed material outside reference contrast");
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
    const auto match=repetition(field,side,mean);
    if (!(match<(channel==3 ? d::developed_repeat : d::natural_repeat)))
        throw std::runtime_error("Repeated map cells aligned across the projected terrain");
    if (channel==3 && std::abs(mean-d::neutral)>1./255)
        throw std::runtime_error("Urban contrast biased the underlying survey");
    if (!(deviation>=d::min_contrast && inside>0 && seam*(side-1)<=d::wrap_ratio*inside))
        throw std::runtime_error("Detail flattened or a periodic seam appeared at flight scale");
    std::cout<<(channel==3 ? "Developed" : "Natural")<<" at "<<d::review_spacing_m<<" m, deviation "
             <<deviation<<", wrap/interior "<<seam*(side-1)/inside<<", projected wrap correlation "<<match<<'\n';
}
} // namespace

int main() {
    projection();
    const auto map=world::cover::field::texture();
    if (map.size()!=4*width*width) throw std::runtime_error("Missing projected surface");
    developedLight(map);
    inspect(map,1);
    inspect(map,3);
}
