#pragma once
#include "eola.hpp"
#include "eola_garden.hpp"
#include "woodland.hpp"

namespace world::eola {
namespace g = eola_garden;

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
        return woodland::Forest(std::move(group));
    }();
    return vegetation;
}
} // namespace world::eola
