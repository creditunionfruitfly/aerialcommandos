#pragma once
#include "eola.hpp"
#include "eola_garden.hpp"
#include "woodland.hpp"
#include "lake_walk.hpp"
#include "boulevards.hpp"
#include "skyline.hpp"
#include "terrain.hpp"

namespace world::eola {
namespace g = eola_garden;

// Keep plantings off the street beds, commercial footprints and wet ground.
inline void avenues(std::vector<woodland::Tree>& group) {
    namespace b = boulevards;
    detail::Random rng{std::uint32_t(b::seed)};
    constexpr auto measured=std::size(urban::inland::crowns);
    static_assert(measured<=std::size_t(b::count));
    auto limit=group.size()+std::size_t(b::count)-measured;
    const auto plant=[&](vec2 pt,float observed=0) {
        if (group.size()>=limit || cityEdge(pt)<=central::feather_m) return;
        if (observed==0 && (std::abs(pt.x)>b::far_east_m || std::abs(pt.y)>b::far_south_m)) return;
        const auto r=observed>0 ? observed/b::height : rng.range(b::radius_min,b::radius_max);
        if (offset(pt)<g::limit_m+r) return;
        for (const auto& road : urban::traces) if (road.gap(pt)<b::clear_m) return;
        for (const auto& site : urban::lakefront()) {
            const auto v=pt-site.lot.center;
            const auto d=glm::abs(vec2(glm::dot(v,site.right),glm::dot(v,site.along)));
            if (glm::all(glm::lessThan(d,site.lot.size*.5f+r))) return;
        }
        const auto place=projected(reference+horizontal(pt),fort());
        if (inlandWater(place)) return;
        const auto surface=atlas().floor(place);
        if (surface<b::dry_m) return;
        const auto base=horizontal(pt,surface-s::level_m);
        group.push_back({base,r,r*b::height,rng.unit()*turn});
    };
    for (const auto& street : urban::traces) {
        const auto span=street.to()-street.from();
        const auto tangent=glm::normalize(span);
        const auto side=vec2(-tangent.y,tangent.x);
        for (float d=rng.unit()*b::spacing_m; d<glm::length(span); d+=b::spacing_m) {
            if (rng.unit()>b::line_fraction) continue;
            const auto setback=street.width*.5f+rng.range(b::edge_low_m,b::edge_high_m);
            plant(street.from()+tangent*d+side*(rng.unit()<.5f?setback:-setback));
        }
    }
    for (int n=0; n<int(b::attempts) && group.size()<limit; ++n) {
        const vec2 at{rng.range(-b::far_east_m,b::far_east_m),rng.range(-b::far_south_m,b::far_south_m)};
        for (int i=0; i<int(b::cluster_count); ++i) {
            const auto angle=rng.unit()*turn;
            plant(at+circle(angle)*(rng.unit()*b::grove_m));
        }
    }
    // Preserve the total count and the lakeside planting. The outer
    // canopy follows dry, green cells with measured vertical relief.
    limit+=measured;
    for (const auto& q : urban::inland::crowns) plant(vec2(q),q.z);
}

inline const woodland::Forest& trees() {
    static const auto vegetation = [] {
        detail::Random rng{std::uint32_t(g::seed)};
        std::vector<woodland::Tree> group;
        group.reserve(std::size_t(g::groves*g::group_max));
        for (int i=0; i<int(g::groves); ++i) {
            const auto angle = turn*(float(i)+rng.unit())/g::groves;
            const auto n = int(rng.range(g::group_min,g::group_max));
            for (int j=0; j<n; ++j) {
                const auto a = angle+rng.range(-g::cluster_rad,g::cluster_rad);
                if (std::abs(std::remainder(a-glm::radians(s::quay_deg),turn)) < g::quay_clear_rad) continue;
                const auto distance = rng.unit()<g::inner_fraction ? rng.range(g::vine_m,g::inner_m) :
                                                                   rng.range(g::outer_m,g::limit_m);
                const auto p = horizontal(circle(a)*(shore(a)+distance),profile(distance));
                const auto size = rng.range(g::radius_min_m,g::radius_max_m);
                group.push_back({p,size,size*g::height_factor,rng.unit()*turn});
            }
        }
        avenues(group);
        woodland::Forest park(std::move(group));
        namespace p=lake_walk;
        detail::Random wet{std::uint32_t(p::reed_seed)};
        for (int i=0;i<int(p::clumps);++i) {
            const auto sector=wet.unit()*turn;
            for (int j=0;j<int(p::blades);++j) {
                const auto a=sector+wet.range(-p::clump_rad,p::clump_rad);
                if (std::abs(std::remainder(a-glm::radians(s::quay_deg),turn))<p::skip_rad) continue;
                const auto d=wet.range(p::water_min_m,p::water_max_m);
                park.reeds.push_back(horizontal(circle(a)*(shore(a)+d),profile(d)-p::root_m));
            }
        }
        return park;
    }();
    return vegetation;
}
} // namespace world::eola
