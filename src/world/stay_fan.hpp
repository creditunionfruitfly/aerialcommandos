#pragma once
#include "crossing.hpp"
#include "girder.hpp"
#include <array>

namespace world::tampa::fan {
namespace g=girder;
constexpr unsigned lines=unsigned(line::stay_count);
constexpr unsigned sections=unsigned(g::coverage_segments);
static_assert(lines>1 && sections && g::stripe_width>0 && g::stripe_width<.5f);

// A span viewed edge-on still needs round cross sections. The side view
// gets a separate entry and exit threshold in angle and distance.
inline bool filtered(vec3 relative,bool active) {
    const auto axis=glm::normalize(line::axis);
    const auto normal=vec3(axis.z,0,-axis.x);
    const auto range=std::abs(glm::dot(relative,normal));
    const auto angle=active ? g::stay_alignment-g::stay_margin : g::stay_alignment;
    const auto side=active ? g::stay_face_m : g::stay_face_m+g::stay_release_m;
    return range>side && range>angle*glm::length(relative);
}

// Each strip extends halfway to the adjacent stay. A smooth stripe in
// its UVs has mean coverage stripe_width. Preserve the physical line
// width by reducing opacity where the strips spread out by the deck.
struct Edge {
    vec3 at;
    vec2 uv;
    float opacity;
};
struct Cable {
    vec3 mast,foot;
    vec3 point(float t) const { return glm::mix(mast,foot,t); }
};

inline float stripe(float u) {
    return 1.f-glm::smoothstep(0.f,g::stripe_width,std::abs(u-.5f));
}

inline void panels(auto submit) {
    unsigned index=0;
    std::array<Cable,lines> group{};
    stays([&](vec3 mast,vec3 foot) {
        group[index++]={mast,foot};
        if (index<lines) return;
        index=0;
        for (unsigned i=0;i<lines;++i) {
            const auto& stay=group[i];
            const auto axis=glm::normalize(stay.foot-stay.mast);
            const auto row=[&](float t) {
                const auto center=stay.point(t);
                const auto across=[&](unsigned j,float side) {
                    const auto neighbor=group[j].point(t);
                    const auto edge=(center+neighbor)*.5f;
                    const auto width=glm::length(glm::cross(axis,neighbor-center))*.5f;
                    const float scale=width*g::stripe_width/line::stay_radius_m;
                    const auto tip=(j<i)==(side<0) ? edge : center+(center-edge);
                    return Edge{tip,{.5f+side*std::min(1.f,scale)*.5f,t},
                                std::min(1.f,1.f/scale)};
                };
                const auto left=across(i ? i-1 : i+1,-1);
                const auto right=across(i+1<lines ? i+1 : i-1,1);
                return std::array{left,Edge{center,{.5f,t},(left.opacity+right.opacity)*.5f},right};
            };
            auto a=row(0);
            for (unsigned j=1;j<=sections;++j) {
                const auto b=row(float(j)/float(sections));
                for (unsigned k=0;k<2;++k) submit(a[k],a[k+1],b[k+1],b[k]);
                a=b;
            }
        }
    });
}
} // namespace world::tampa::fan
