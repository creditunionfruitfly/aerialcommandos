#pragma once
#include "approach.hpp"
#include "bay_grove.hpp"
#include "woodland.hpp"

namespace world::tampa {
inline vec2 shadeOrigin() {
    return approach::position(bay_grove::anchor_m,bay_grove::anchor_offset_m);
}

inline vec3 groveCenter() { return bridge() + detail::horizontal(shadeOrigin()); }

inline const woodland::Forest& shadeTrees() {
    namespace g = bay_grove;
    static const auto trees = [] {
        detail::Random rng{std::uint32_t(g::seed)};
        woodland::Forest forest(std::vector<woodland::Tree>{});
        for (const auto& plot : traces::bank_grove) {
            for (unsigned i = 0; i < unsigned(g::stems); ++i) {
                const auto radial = detail::circle(detail::turn*rng.unit());
                const auto q = vec2(plot) + radial * (plot.z*std::sqrt(rng.unit()));
                if (std::abs(q.y - lateral(q.x)) < g::safe_m) continue;
                const auto banks = approach::limits(traces::bank_north,q.x);
                const float inland = approach::depth(traces::bank_north,q.x,banks,q.y);
                if (inland < causeway::open_m + g::margin_m) continue;
                const auto xz = approach::position(q.x,q.y) - shadeOrigin();
                const auto at = detail::horizontal(xz,causeway::crown_m-g::inset_m);
                const float angle = rng.unit()*detail::turn;
                if (i % unsigned(g::palm_period) == 0) {
                    const float h = rng.range(g::stem_min_m,g::stem_max_m);
                    forest.palms.push_back({at,h,detail::horizontal(detail::circle(angle))*h*plants::palm_sway});
                } else {
                    const float r = rng.range(g::radius_min_m,g::radius_max_m);
                    forest.trees.push_back({at,r,r*g::height_factor,angle});
                }
            }
        }
        return forest;
    }();
    return trees;
}
} // namespace world::tampa
