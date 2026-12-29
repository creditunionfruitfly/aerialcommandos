#pragma once

#include "geo.hpp"
#include <stdexcept>

namespace world::tampa {
inline glm::vec3 location(std::string_view id) {
    for (const auto& p : points())
        if (p.id == id) return glm::vec3(local(p.point, fort()));
    throw std::logic_error("Tampa scenery anchor is missing");
}
inline glm::vec3 bridge() {
    static const auto point = location("sunshine-skyway");
    return point;
}
inline glm::vec3 city() {
    static const auto point = location("tampa");
    return point;
}
} // namespace world::tampa
