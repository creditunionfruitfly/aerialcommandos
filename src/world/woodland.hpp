#pragma once
#include "canopy.hpp"
#include "fronds.hpp"
#include "geo.hpp"
#include "grass.hpp"
#include "loofah_service.hpp"
#include "plants.hpp"
#include "runway.hpp"
#include <utility>

namespace world::woodland {
namespace a = airfield;
namespace c = canopy;
namespace f = fronds;
namespace p = plants;
namespace yard = loofah_service;
namespace grass = detail::grass;
using detail::turn, detail::up, detail::horizontal, detail::circle, detail::Random;
using glm::vec2, glm::vec3;
inline constexpr float ground = runway::center.y - a::apron_drop_m;
inline constexpr vec3 east{1,0,0}, south{0,0,1};

struct Tree {
    vec3 base;
    float radius, height, bearing;
};

inline bool clear(vec2 at) {
    if (std::abs(at.x) < c::clear_x_m) return false;
    if (std::abs(at.y) < c::clear_z_m && (at.x > 0 ? at.x < c::edge_east_m : -at.x < c::edge_west_m))
        return false;
    return loofah::radius(at.x,at.y) < c::bank_limit;
}

inline vec3 root(vec2 at) {
    return horizontal(at,loofah::elevation(loofah::radius(at.x,at.y)));
}

struct Palm {
    vec3 base;
    float height;
    vec3 bend;
    vec3 trunk(float t) const { return base + up*(height*t) + bend*(t*(1.f-.5f*t)); }
    vec3 crown() const { return trunk(1); }
};

// Generate once from the same plan for each player and the portable tests.
// Ground cover follows the analytic island profile even when a grid arrives.
struct Forest {
    std::vector<Tree> trees;
    std::vector<Palm> palms;
    std::vector<vec3> reeds;
    explicit Forest(std::vector<Tree> planting) : trees(std::move(planting)) {}
    Forest() {
        hammocks();
        rows();
    }

  private:
    void hammocks() {
        Random rng{std::uint32_t(c::seed)};
        trees.reserve(std::size_t(c::count));
        for (int n = 0; n < int(c::count); ++n) {
            const float angle = rng.unit()*turn;
            const auto pole = loofah::shore(angle)*rng.range(p::clear_radius,c::bank_limit);
            if (!clear(pole)) continue;
            // Prefer wetter locations. Elongated groves follow the shore.
            if (grass::moisture(pole) > loofah_cover::islands && rng.unit() < c::core_area) continue;
            const auto along = circle(angle+turn*.25f+rng.range(-c::turn_rad,c::turn_rad));
            const auto normal = vec2(-along.y,along.x);
            const auto amount = int(rng.range(c::clumps_low,c::clumps_high));
            const float stretch = rng.range(c::forest_drift_m,c::finger_m);
            for (int j = 0; j < amount; ++j) {
                const auto ray = circle(rng.unit()*turn);
                const auto q = ray * std::sqrt(rng.unit());
                const auto at = pole + along*(q.x*stretch) + normal*(q.y*c::forest_narrow_m);
                if (!clear(at)) continue;
                const float r = rng.range(c::radius_low,c::radius_high);
                const float h = r*c::height_factor*(1.f+rng.range(-c::height_variation,c::height_variation));
                trees.push_back({root(at),r,h,rng.unit()*turn});
                if (trees.size() == std::size_t(c::count)) return;
            }
        }
    }

    void rows() {
        Random random{std::uint32_t(f::seed)};
        const auto palm = [&](vec3 at) {
            const float height = random.range(f::palm_min_m,f::palm_max_m);
            const auto bend = horizontal(circle(random.unit()*turn))*height*p::palm_sway;
            palms.push_back({at,height,bend});
        };
        for (int i = 0; i < int(f::palm_trees); ++i) {
            if (i < int(p::inner_reserve)) {
                const auto line = float(i) - p::inner_reserve*.5f;
                palm({-p::line_west_m, ground, p::line_pitch_m*line});
            } else {
                for (int attempt = 0; attempt < int(c::test_count); ++attempt) {
                    const auto shore = loofah::shore(random.unit()*turn);
                    const auto point = shore * random.range(p::clear_radius,p::plant_limit);
                    if (!clear(point)) continue;
                    palm(root(point));
                    break;
                }
            }
        }
        for (int i = 0; i < int(yard::tree_count); ++i) {
            const vec3 at = yard::tree_line + south*(yard::tree_pitch_m*float(i));
            palm(at+up*ground);
            palm(at-east*yard::tree_pitch_m+up*ground);
        }
        for (int i = 0; i < int(f::outside_apron); ++i) {
            const auto x = c::row_east_m + random.range(-c::row_stagger_m,c::row_stagger_m);
            palm({x,ground,f::avenue_south_m+float(i)*f::avenue_pitch_m});
        }
    }
};

inline const Forest& forest() {
    static const Forest cover;
    return cover;
}
} // namespace world::woodland
