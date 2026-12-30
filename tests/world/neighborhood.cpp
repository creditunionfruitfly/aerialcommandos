#include "assets.hpp"
#include "easy.hpp"
#include "world/neighborhood.hpp"
#include "world_review.hpp"
#include <stdexcept>

namespace {
using namespace world;
namespace n=neighborhood;
namespace k=parcel_shape;
namespace view=world_review;

constexpr float clearance=easy::clearance_m-ground_palette::flight_radius_m;
static_assert(k::house_m.z+k::max_rise_m<clearance);
static_assert(k::shop_max_m+k::plant_size.y<clearance);
static_assert(k::tree_cap_m<clearance);

void require(bool ok,const char* message) {
    if (!ok) throw std::runtime_error(message);
}

enum class View { clear, developed, marsh };

struct Flight {
    Stream stream;
    n::Grid grid;

    bool advance(glm::vec3 eye) {
        unsigned edits=0;
        const bool changed=grid.advance(projected(eye,fort()),eye.y,
            [&](unsigned,const n::Sector& group,bool show) {
                require(++edits==1,"Rebuilt two parcel sectors in one turn");
                require(show || group.visible,"Published an empty neighborhood twice");
                require(group.pattern.size()==group.sites.size(),"Parcel addresses changed during flight");
            });
        require(changed==(edits==1),"Missing parcel change notice");
        return changed;
    }

    unsigned visit(glm::vec3 eye,View expected) {
        test::settle(stream,projected(eye,fort()));
        for (unsigned i=0;i<n::count;++i) advance(eye);
        require(!advance(eye),"Rebuilding stationary parcels");
        unsigned roofs=0,trees=0,wild=0;
        for (const auto& sector : grid.sectors) {
            require(sector.ready && !sector.pattern.empty(),"Missing parcel sector");
            bool visible=false;
            for (std::size_t i=0;i<sector.pattern.size();++i) {
                const auto& p=sector.pattern[i];
                const auto address=sector.tile*n::span+p.center*ground_detail::metres_per_pixel;
                const auto projected=n::unproject(address);
                const auto residual=glm::length(cover::coordinates(projected)*n::span-address);
                require(residual<=n::cfg::error_m,"Parcel left the corresponding patch of paint");
                const auto& site=sector.sites[i];
                if (!site.occupied()) continue;
                visible=true;
                const auto at=site.base;
                require(!protectedFlight(at.x,at.z),"Residential scenery in the quiet zone");
                require(at.y==height(at.x,at.z) && at.y>=n::cfg::dry_m,"Wrong foundation grade");
                require(site.size>n::cfg::minimum && site.size<=1,"Incorrect parcel fade");
                require(site.along.x*site.across.y>site.along.y*site.across.x,"Inverted footprint");
                const auto center=world::projected(at,fort());
                require(!eola::inlandWater(center),"Building or tree standing in a lake");
                const auto land=atlas().sample(center);
                if (land.layers.w<n::cfg::built_fraction) {
                    require(p.kind==n::Kind::crown && site.tint==floodplain::tree_tint,"House in the marsh");
                    require(land.woody>=floodplain::root_cover && land.shore<0,"Tree off a dry woody patch");
                    ++wild;
                } else if (p.kind==n::Kind::crown) ++trees;
                else ++roofs;
            }
            require(visible==sector.visible,"Empty parcel sector visible");
        }
        if (expected==View::developed) require(roofs>0 && trees>0,"Approach lost its roofs or trees");
        else if (expected==View::marsh) require(!roofs && wild,"Missing wetland canopy or displaced buildings");
        else require(!roofs && !trees && !wild,"Residential scenery displaced authored shoreline");
        return wild;
    }
};

void wetland(Flight& flight) {
    const auto start=eola::reference+view::trail_lake_m;
    const auto end=eola::reference+view::trail_reeds_m;
    flight.visit(start,View::clear);
    const auto frames=unsigned(glm::ceil(glm::distance(start,end)*easy::tick_hz/easy::boost_mps));
    bool entered=false;
    for (unsigned i=1;i<=frames;++i) {
        const auto eye=glm::mix(start,end,float(i)/float(frames));
        if (!flight.advance(eye) || entered) continue;
        for (const auto& sector:flight.grid.sectors) {
            for (const auto& site:sector.sites) {
                if (!site.occupied() || site.tint!=floodplain::tree_tint) continue;
                require(site.size<1,"First treeline appeared without a fade");
                entered=true;
            }
        }
    }
    require(entered && flight.visit(end,View::developed)>0,"Low flight missed the woody patches");
    auto high=eola::reference+view::marsh_banks_m;
    flight.visit(high,View::marsh);
    high.y=view::high_m;
    require(!flight.advance(high) && !flight.grid.active,"Wetland drew geometry above cruise");
    const auto grass=cover::classify(95,0);
    const auto wood=cover::classify(90,0);
    require(grass.woody==0 && wood.woody==1,"Emergent vegetation acquired woody cover");
}

void approach(Flight& flight) {
    const auto start=eola::reference+view::lake_run_m;
    auto eye=start;
    eye.y=view::high_m;
    require(!flight.advance(eye) && !flight.grid.active,"Raised parcels above cruise cut");
    flight.visit(start,View::developed);
    const auto flat=glm::vec3(view::lake_run_m.x,0,view::lake_run_m.z);
    const auto step=glm::normalize(flat)*(easy::boost_mps/easy::tick_hz);
    const auto frames=unsigned(glm::length(flat)/glm::length(step));
    for (unsigned i=1;i<=frames;++i) {
        eye=start-step*float(i);
        flight.advance(eye);
        const auto point=projected(eye,fort());
        const auto uv=cover::coordinates(glm::vec2(point.east,point.north));
        for (const auto& group : flight.grid.sectors) {
            const auto next=glm::floor(uv-group.middle+.5f);
            const auto range=glm::length(uv-group.middle-next)*n::span;
            if (range<n::cfg::full_m)
                require(group.tile==next,"Unfilled repeat in the near view");
        }
    }
    eye.y=view::pass_m;
    flight.visit(eye,View::developed);
}
} // namespace

int main() {
    cover::field::Plan plan;
    const auto map=cover::field::texture(&plan);
    require(map==cover::field::texture(),"Requesting parcel positions changed the distant material");
    if (!test::available()) return 0;
    Flight flight;
    flight.grid.reset(plan);
    flight.stream.load(test::directory());
    flight.visit(glm::vec3(0),View::clear);
    approach(flight);
    flight.visit(tampa::city()+view::tampa_run_m,View::developed);
    flight.visit(tampa::bridge(),View::clear);
    wetland(flight);
}
