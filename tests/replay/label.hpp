#pragma once
#include "game/gags.hpp"
#include "jar_ink.hpp"
#include <cmath>

namespace rehearsal {
// Project the eye into the bottle frame. The cylinder can hide one end
// even with the middle of the label turned towards the lens.
inline bool readable(const game::Gesture& pose,glm::vec3 eye) {
    const auto lens=glm::inverse(pose.twist)*(eye-pose.bottle);
    const auto centre=glm::radians(jar_ink::turn_degrees);
    const auto half=(jar_ink::width+jar_ink::stroke)/(2*jar_ink::radius);
    for(float angle:{centre-half,centre+half}) {
        const glm::vec3 normal{-std::sin(angle),0,-std::cos(angle)};
        if(glm::dot(lens,normal)<=jar_ink::radius)return false;
    }
    return std::abs(std::atan2(-lens.x,-lens.z)-centre)*jar_ink::radius<=jar_ink::stroke;
}
} // namespace rehearsal
