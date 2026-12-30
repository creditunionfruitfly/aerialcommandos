#pragma once
#include "riverwalk.hpp"
#include "river_trees.hpp"
#include "woodland.hpp"

namespace world::tampa::river {
namespace t = river_trees;
inline constexpr vec3 groves[] =
#include "river_groves.inc"
;

inline const woodland::Forest& gardens() {
    static const auto groups=[] {
        detail::Random rng{std::uint32_t(t::seed)};
        woodland::Forest plantsHere(std::vector<woodland::Tree>{});
        std::vector<vec2> occupied;
        occupied.reserve(std::size_t(t::limit));
        constexpr auto measured=std::size(urban::bay::crowns);
        static_assert(measured<=std::size_t(t::limit));
        auto limit=std::size_t(t::limit)-measured;
        const auto plant=[&](vec2 p,bool onWalk,float observed=0) {
            if (occupied.size()>=limit ||
                (observed==0 && glm::any(glm::greaterThan(glm::abs(p),vec2(t::reserved_m)))) ||
                margin(p)<=g::edge_m) return;
            const float ground=surface(p);
            if (ground<g::min_m) return;
            const auto radius=observed>0 ? observed/t::height_factor : rng.range(t::radius_min_m,t::radius_max_m);
            for (const auto& road : urban::arteries) if (road.gap(p)<radius*t::street_bias) return;
            for (const auto& site : urban::downtown()) {
                const auto v=p-site.lot.center;
                const auto delta=glm::abs(vec2(glm::dot(v,site.right),glm::dot(v,site.along)));
                if (glm::all(glm::lessThan(delta,site.lot.size*.5f+radius))) return;
            }
            for (const auto& bank : walks()) {
                const auto a=xz(bank.start.at(bank.center(),0));
                const auto b=xz(bank.end.at(bank.center(),0));
                const urban::Road path{bank.width,a.x,a.y,b.x,b.y};
                if (path.gap(p)<t::bank_inset_m) return;
            }
            for (auto prior : occupied)
                if (glm::dot(p-prior,p-prior)<t::spacing_m*t::spacing_m) return;
            occupied.push_back(p);
            const auto root=horizontal(p,ground-t::root_m);
            const auto angle=rng.unit()*detail::turn;
            if (onWalk && plantsHere.palms.size()<std::size_t(t::palm_limit) && rng.unit()<t::palm_weight) {
                const auto height=rng.range(t::palm_min_m,t::palm_max_m);
                plantsHere.palms.push_back({root,height,horizontal(detail::circle(angle))*height*plants::palm_sway});
            } else plantsHere.trees.push_back({root,radius,radius*t::height_factor,angle});
        };
        // Shade first follows the public walking route, then street trees,
        // then the wider planted belts on either side of the river.
        for (const auto& bank : walks()) {
            const float offset=bank.land*t::path_m;
            const auto a=xz(bank.start.at(offset,0)), b=xz(bank.end.at(offset,0));
            const float length=glm::distance(a,b);
            for (float s=rng.unit()*t::quay_step_m;s<length;s+=t::quay_step_m) {
                if (rng.unit()<t::path_density) plant(glm::mix(a,b,s/length),true);
            }
        }
        for (const auto& road : urban::aisles) {
            const auto vector=road.to()-road.from();
            const auto direction=glm::normalize(vector);
            const vec2 outside(direction.y,-direction.x);
            for (float s=rng.unit()*t::pitch_m;s<glm::length(vector);s+=t::pitch_m) {
                if (rng.unit()>t::row_density) continue;
                const auto roadSide=rng.unit()>.5f ? -1.f:1.f;
                const float offset=road.width*.5f+t::setback_m+rng.unit()*t::jitter_m;
                plant(road.from()+s*direction+roadSide*offset*outside,false);
            }
        }
        for (unsigned pass=0;pass<unsigned(t::tests_per_park);++pass) {
            if (occupied.size()>=limit) break;
            for (const auto& patch : groves) {
                const auto axis=detail::circle(rng.unit()*detail::turn);
                plant(vec2(patch)+axis*(patch.z*std::sqrt(rng.unit())),false);
            }
        }
        // The survey shifts part of the planting budget to the outskirts.
        limit+=measured;
        for (const auto& q : urban::bay::crowns) plant(vec2(q),false,q.z);
        return plantsHere;
    }();
    return groups;
}
} // namespace world::tampa::river
