#pragma once
#include "chart_settings.hpp"
#include "cover.hpp"
#include "eola.hpp"
#include "eola_garden.hpp"
#include "ground_map.hpp"
#include "harbor.hpp"
#include "parcel_shape.hpp"
#include "skyline.hpp"
#include "terrain.hpp"
#include <array>
#include <limits>
#include <span>

// The generated parcel map belongs to the whole projection. A single
// repeat is resident near the eye. Each sector owns exactly its part of
// that repeat and follows it to the next wrap as the aircraft crosses it.
namespace world::neighborhood {
using glm::vec2,glm::vec3;
using cover::field::Kind,cover::field::Parcel;
namespace cfg = parcel_layout;
namespace d = ground_detail;
constexpr unsigned side=unsigned(cfg::sectors);
constexpr unsigned count=side*side;
constexpr float span=d::pixels*d::metres_per_pixel;
static_assert(cover::field::width%side==0 && cfg::show_below_m<cfg::hide_above_m);

// Undo cover::coordinates in map metres. The offset is a slowly changing
// field. Iterating it also reproduces the local shear of the painted lots.
inline vec2 unproject(vec2 address) {
    auto p=address;
    for (unsigned i=0;i<unsigned(cfg::iterations);++i) p=address-cover::shift(p);
    return (p.x*vec2(1,d::axis)+p.y*vec2(d::axis,-1))/(1.f+d::axis*d::axis);
}

struct Site {
    vec3 base{0};
    vec2 along{0}, across{0};
    float size=1, tint=1;
    bool operator==(const Site&) const = default;
    bool occupied() const { return base.y>0; }
};

inline bool reserved(vec2 p,float reach,std::span<const urban::Building> towers,
                     std::span<const urban::Road> streets) {
    for (const auto& road : streets)
        if (road.gap(p)<reach+cfg::road_margin_m) return true;
    for (const auto& site : towers) {
        const auto v=p-site.lot.center;
        const auto d=glm::abs(vec2(glm::dot(v,site.right),glm::dot(v,site.along)));
        if (glm::all(glm::lessThan(d,site.lot.size*.5f+reach+district::alley_m))) return true;
    }
    return false;
}

inline bool clear(vec2 p,float reach) {
    if (protectedFlight(p.x,p.y)) return false;
    if (std::abs(p.x)<2*airfield::island_east_m && std::abs(p.y)<2*airfield::island_south_m)
        return false;
    const auto orlando=p-eola::pin;
    if (eola::cityEdge(orlando)>-reach) {
        if (eola::offset(orlando)<eola_garden::limit_m+cfg::park_margin_m+reach) return false;
        if (reserved(orlando,reach,urban::lakefront(),urban::traces)) return false;
    }
    const auto bay=tampa::river::relative(p);
    if (std::max(std::abs(bay.x),std::abs(bay.y))<river_grid::reserve_m+reach) {
        if (reserved(bay,reach,urban::downtown(),urban::arteries)) return false;
        // The authored shoreline and river gardens already own both
        // banks. Keep the full transition to their surveyed grade clear.
        const float margin=tampa::river::margin(bay);
        if (margin>-reach) {
            if (margin<river_grid::edge_m+reach) return false;
            const auto xy=(bay-tampa::river::corner)/river_grid::step_m;
            const auto cell=tampa::river::cell(unsigned(xy.x+.5f),unsigned(xy.y+.5f));
            if (cell.wet() || cell.border()<river_grid::shelf_m+reach) return false;
        }
    }
    return true;
}

inline Site locate(const Parcel& entry,vec2 tile) {
    const auto address=tile*span+entry.center*d::metres_per_pixel;
    const auto point=unproject(address);
    const Projected place{point.x,point.y};
    const auto land=atlas().sample(place);
    if (land.elevation<cfg::dry_m || land.shore>=0) return {};
    const bool plant=entry.kind==Kind::crown;
    const bool wild=land.layers.w<cfg::built_fraction;
    if (wild) {
        // Reuse only existing crown slots on dry woody ground. No parcel
        // walls, streets or extra geometry are admitted into a marsh.
        if (!plant || land.woody<floodplain::root_cover) return {};
        const auto reeds=cover::patchGrain(point,cover_style::wetland);
        if (cover::marsh(land,point,reeds).crowns<floodplain::root_cover) return {};
    }
    const auto at=detail::xz(vec3(local(place,fort())));
    const auto r=entry.radius*d::metres_per_pixel*(wild ? floodplain::tree_scale : 1.f);
    const auto foot=[&](vec2 axis) {
        const auto v=unproject(address+axis)-unproject(address-axis);
        return vec2(v.x,-v.y)*.5f;
    };
    const auto u=plant ? vec2(r.x*cfg::crown_scale,0) : foot({r.x,0});
    const auto v=plant ? vec2(0,r.y*cfg::crown_scale) : foot({0,r.y});
    const auto extent=plant ? u.x : std::max(glm::length(u+v),glm::length(u-v));
    if (land.shore>-extent || !clear(at,extent) || eola::inlandWater(place)) return {};
    const auto y=height(at.x,at.y);
    if (y<cfg::dry_m) return {};
    if (!plant) {
        for (auto p : {at+u+v,at+u-v,at-u+v,at-u-v}) {
            const auto ground=height(p.x,p.y);
            if (ground<cfg::dry_m || std::abs(ground-y)>cfg::grade_m ||
                eola::inlandWater(projected(detail::horizontal(p),fort()))) return {};
        }
    }
    const auto tone=parcel_shape::tone;
    const auto tint=plant ? (wild ? floodplain::tree_tint : 1.f)
                          : std::min(tone.z,tone.x+land.tint.g*tone.y);
    return {detail::horizontal(at,y),u,v,1,tint};
}

struct Sector {
    std::vector<Parcel> pattern;
    std::vector<Site> sites;
    vec2 middle{0}, tile{0};
    vec3 relative{0};
    std::uint32_t revision=0;
    bool ready=false;
    bool visible=false;
};

struct Grid {
    std::array<Sector,count> sectors;
    bool active=false;

    void reset(std::span<const Parcel> plan) {
        active=false;
        for (auto& sector : sectors) sector={};
        for (auto entry : plan) {
            const auto uv=glm::fract(entry.center/d::pixels);
            const auto key=glm::uvec2(uv*float(side));
            auto& sector=sectors[key.y*side+key.x];
            sector.middle=(vec2(key)+.5f)/float(side);
            entry.center=uv*d::pixels;
            sector.pattern.push_back(entry);
        }
        for (auto& sector : sectors) sector.sites.resize(sector.pattern.size());
    }

    // Refresh at most one sector per frame, nearest stale sector first.
    // A tile revision can leave the entire sector identical. In that case
    // there is no draw edit, vertex upload or photo accumulation restart.
    template<class Publish>
    bool advance(Projected eye,float elevation,Publish publish) {
        const auto cut=active ? cfg::hide_above_m : cfg::show_below_m;
        active=elevation<cut && eye.east>=0 && eye.north>=0 &&
               eye.east<=chart_settings::extent_m && eye.north<=chart_settings::extent_m;
        if (!active) return false;
        const auto uv=cover::coordinates(vec2(eye.east,eye.north));
        const auto revision=atlas().revision();
        float best=std::numeric_limits<float>::max();
        unsigned selected=count;
        vec2 tile{0};
        vec3 relative{0};
        // Feather the transition onto the original paint through a broad
        // annulus. Work in the same projected metres as the parcel edges.
        const float height=elevation*cfg::vertical;
        constexpr float radius=span*std::numbers::sqrt2_v<float>*.5f/float(side);
        for (unsigned i=0;i<count;++i) {
            const auto& sector=sectors[i];
            const auto next=glm::floor(uv-sector.middle+.5f);
            const auto delta=vec3((uv-(sector.middle+next))*span,height);
            const float distance=glm::length(delta);
            float priority=distance;
            if (sector.ready && sector.tile==next && sector.revision==revision) {
                const auto previous=glm::length(sector.relative);
                if (!sector.visible && distance>cfg::end_m+radius) continue;
                if (distance<cfg::full_m-radius && previous<cfg::full_m-radius) continue;
                const auto radial=std::abs(previous-distance);
                if (radial<cfg::refresh_m && glm::distance(sector.relative,delta)<radius*2.f) continue;
                // Refresh the attenuation after new sectors and terrain
                // revisions. In particular a fast dive may wrap several
                // rows before the first one has completely faded in.
                priority=span+std::max(0.f,distance-radial);
            }
            if (priority<best) { selected=i; best=priority; tile=next; relative=delta; }
        }
        if (selected==count) return false;
        auto& sector=sectors[selected];
        bool changed=false, occupied=false;
        for (std::size_t i=0;i<sector.pattern.size();++i) {
            const auto& entry=sector.pattern[i];
            const auto offset=entry.center*d::metres_per_pixel-sector.middle*span;
            const auto distance=glm::length(relative-vec3(offset,0));
            const auto end=cfg::end_m-cfg::feather_m*(.5f+detail::noise(int(entry.center.x),int(entry.center.y)));
            const auto size=1.f-glm::smoothstep(cfg::full_m,end,distance);
            Site site;
            if (size>cfg::minimum) {
                site=locate(entry,tile);
                if (site.occupied()) site.size=size;
            }
            if (site!=sector.sites[i]) changed=true;
            occupied|=site.occupied();
            sector.sites[i]=site;
        }
        sector.ready=true;
        sector.revision=revision;
        sector.tile=tile;
        sector.relative=relative;
        if (changed) publish(selected,sector,occupied);
        sector.visible=occupied;
        return changed;
    }
};
} // namespace world::neighborhood
