#pragma once
#include "sim/flight.hpp"
#include <glm/gtc/matrix_transform.hpp>

// Nose along -Z at zero heading. Pose the canopy and airframe with the same interpolated state.
inline glm::mat4 jetPose(const sim::State& jet) {
    using glm::vec3;
    auto pose = glm::translate(glm::mat4(1), jet.position);
    pose = glm::rotate(pose, -jet.heading, vec3(0, 1, 0));
    pose = glm::rotate(pose, jet.climb, vec3(1, 0, 0));
    return glm::rotate(pose, -jet.bank, vec3(0, 0, 1));
}
