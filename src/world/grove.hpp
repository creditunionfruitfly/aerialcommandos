#pragma once

#include "woodland.hpp"
#include <array>

namespace world::woodland {
// A spheroid around the crown and a narrow one following the stem let a
// pilot fly over a stand, with no collision wall between distinct trees.
struct Shape {
    vec3 center, axis;
    float radius, half;
    unsigned next;

    std::optional<Hit> hit(vec3 start, vec3 direction, float length, float margin) const {
        // Compute in a local frame. A ray may start many kilometres away.
        using glm::dvec3;
        const auto pole = glm::normalize(dvec3(axis));
        const auto scale = [&](dvec3 v) {
            const auto along = pole * glm::dot(v,pole);
            return (v-along)/double(radius+margin) + along/double(half+margin);
        };
        const auto p = scale(dvec3(start)-dvec3(center)), v = scale(dvec3(direction));
        const auto offset = glm::dot(p,p) - 1;
        double travel = 0;
        if (offset > 0) {
            const auto a = glm::dot(v,v), b = glm::dot(p,v);
            if (a <= 0 || b >= 0) return std::nullopt;
            const auto discriminant = b*b - a*offset;
            if (discriminant < 0) return std::nullopt;
            travel = offset / (-b + std::sqrt(discriminant));
            if (travel > length) return std::nullopt;
        }
        const auto n = scale(p+v*travel);
        const auto normal = glm::dot(n,n)>0 ? vec3(glm::normalize(n)) : up;
        return Hit{float(travel),start + direction*float(travel),normal};
    }
};

// One link per shape. Only cells beneath a sweep plus the widest crown are
// inspected. Straight approaches stay outside the occupied cells.
class Grid {
    static constexpr int cols = int(2*c::occlusion_extent_m.x/c::sweep_cell_m);
    static constexpr int rows = int(2*c::occlusion_extent_m.z/c::sweep_cell_m);
    static constexpr glm::ivec2 limit{cols-1,rows-1};
    std::array<unsigned,cols*rows> heads_{};
    std::vector<Shape> shapes_;
    float reach_ = 0, ceiling_ = 0, clearance_ = c::clear_x_m;

    static glm::ivec2 cell(vec3 v) {
        const auto p = detail::xz(v + c::occlusion_extent_m) / c::sweep_cell_m;
        return glm::ivec2(glm::clamp(p,vec2(0),vec2(limit)));
    }
    static std::size_t index(int x, int y) { return std::size_t(y*cols+x); }

    void add(vec3 center, vec3 axis, float radius, float half) {
        const float span = radius + half*glm::length(detail::xz(axis));
        reach_ = std::max(reach_,span);
        ceiling_ = std::max(ceiling_,center.y + std::max(half,radius));
        clearance_ = std::min(clearance_,std::abs(center.x)-span);
        const auto key = cell(center);
        auto& first = heads_[index(key.x,key.y)];
        shapes_.push_back({center,axis,radius,half,first});
        first = unsigned(shapes_.size());
    }
    void stem(vec3 a0, vec3 a1, float radius) {
        add((a0+a1)*.5f, glm::normalize(a1-a0), radius*c::trunk_envelope,
            glm::length(a1-a0)*.5f*c::stem_height);
    }

  public:
    explicit Grid(const Forest& cover) {
        shapes_.reserve(cover.trees.size()*2 + cover.palms.size()*3);
        for (const auto& t : cover.trees) {
            const auto center = t.base + up*(t.height*c::shoulder) + horizontal(circle(t.bearing))*(t.radius*c::lean);
            add(center,up,t.radius*c::crown_width,t.height*c::crown_height);
            stem(t.base,center,c::bark_m);
        }
        for (const auto& palm : cover.palms) {
            const auto r = f::trunk_m*palm.height/f::palm_max_m;
            const auto mid = palm.trunk(.5f);
            add(palm.crown(),up,f::frond_m,f::frond_m*c::palm_height);
            stem(palm.base,mid,r*2.f);
            stem(mid,palm.crown(),r);
        }
    }

    std::optional<Hit> trace(vec3 start, vec3 direction, float range, float radius) const {
        const auto end = start + direction*range;
        if (std::min(start.y,end.y) > ceiling_+radius ||
            std::max(std::abs(start.x),std::abs(end.x)) + radius < clearance_) return std::nullopt;
        const auto low = cell(glm::min(start,end) - (reach_+radius));
        const auto high = cell(glm::max(start,end) + (reach_+radius));
        std::optional<Hit> best;
        for (int j = low.y; j <= high.y; ++j) {
            for (int i = low.x; i <= high.x; ++i) {
                for (auto id = heads_[index(i,j)]; id != 0; id = shapes_[id-1].next) {
                    if (const auto hit = shapes_[id-1].hit(start,direction,range,radius)) {
                        best = hit;
                        range = hit->distance;
                    }
                }
            }
        }
        return best;
    }
};
} // namespace world::woodland
