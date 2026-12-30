#pragma once
#include "harbor.hpp"
#include "skyline.hpp"
#include "riverfront.hpp"

namespace world::tampa::river {
namespace r = riverfront;
using detail::horizontal, detail::xz, detail::up;

// The same cross sections supply the pilot's sweep, banks and bridge views.
struct Frame {
    vec3 center, across, along;
    vec3 at(float lateral, float rise, float forward = 0) const {
        return center + across*lateral + up*rise + along*forward;
    }
};

struct Span {
    const urban::Overpass& road;
    vec2 start, direction;
    float length, low, high, width;
    unsigned bays;

    explicit Span(const urban::Overpass& deck) :
        road(deck), start(road.x0,road.z0), direction(road.x1-road.x0,road.z1-road.z0),
        length(glm::length(direction)), low(surface(start)), high(surface(start+direction)),
        width((road.width - float(road.decks-1)*r::gap_m)/float(road.decks)),
        bays(unsigned(std::ceil(length/r::bay_m))|1u) {
        direction/=length;
    }
    Frame frame(float along) const {
        const auto weight = glm::smoothstep(0.f,road.ramp,std::min(along,length-along));
        const float edge = std::max(g::wall_m,along<length*.5f ? low : high) + r::foot_m;
        const float top = std::lerp(edge,road.level,weight);
        return {horizontal(start+direction*along,top),{direction.y,0,-direction.x},horizontal(direction)};
    }
    float lane(int index) const { return float(index)*(width+r::gap_m)+.5f*(width-road.width); }
    Frame support(unsigned i) const { return frame(length*float(i)/float(bays)); }
    Frame house() const {
        auto q = support(bays/2);
        q.center += q.across*(float(road.house)*.5f*road.width);
        return q;
    }
    template<class F> void pieces(F&& f) const {
        const auto n=unsigned(std::ceil(length/r::pitch_m));
        auto first=frame(0);
        for (unsigned i=1; i<=n; ++i) {
            const auto last=frame(float(i)*length/float(n));
            for (int j=0;j<road.decks;++j) f(first,last,lane(j));
            first=last;
        }
    }
};

inline constexpr vec2 eastShore[] =
#include "river_east.inc"
;
inline constexpr vec2 westShore[] =
#include "river_west.inc"
;
inline constexpr glm::uvec2 shelters[] =
#include "river_shade.inc"
;

struct Quay {
    Frame start, end;
    float land, width;
    bool covered;
    float center() const { return land*(width*.5f-r::toe_m); }
};

inline const std::vector<Quay>& walks() {
    static const auto lines=[] {
        std::vector<Quay> quays;
        const auto trace=[&](std::span<const vec2> points,float land,float width) {
            const auto frame=[&](std::size_t i) {
                const auto axis=glm::normalize(points[std::min(i+1,points.size()-1)] - points[i?i-1:0]);
                return Frame{horizontal(points[i],r::walk_m),{axis.y,0,-axis.x},horizontal(axis)};
            };
            auto from=frame(0);
            for (std::size_t i=1;i<points.size();++i) {
                auto to=frame(i);
                const bool roof=land>0 && std::ranges::any_of(shelters,[&](glm::uvec2 pair) {
                    return i>pair.x && i<=pair.y;
                });
                quays.push_back({from,to,land,width,roof});
                from=to;
            }
        };
        trace(eastShore,1,r::promenade_m);
        trace(westShore,-1,r::towpath_m);
        return quays;
    }();
    return lines;
}
} // namespace world::tampa::river
