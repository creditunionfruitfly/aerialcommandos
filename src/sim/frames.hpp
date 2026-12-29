#pragma once
#include <algorithm>
#include <cmath>
#include <glm/gtc/quaternion.hpp>

namespace sim::frames {
// World columns of the body frame at rest. A positive rotation about a
// body axis banks right, raises the nose or turns right respectively.
inline const glm::dquat north = glm::quat_cast(glm::dmat3{
    glm::dvec3{0, 0, -1}, glm::dvec3{1, 0, 0}, glm::dvec3{0, -1, 0}});

inline glm::dquat attitude(double heading, double pitch, double bank) {
    return north * glm::angleAxis(heading, glm::dvec3(0, 0, 1))
                 * glm::angleAxis(pitch, glm::dvec3(0, 1, 0))
                 * glm::angleAxis(bank, glm::dvec3(1, 0, 0));
}
inline glm::dvec3 toWorld(const glm::dquat& q, glm::dvec3 body) {
    return q * body;
}
inline glm::dvec3 toBody(const glm::dquat& q, glm::dvec3 world) {
    return glm::conjugate(q) * world;
}

struct Angles {
    double heading, pitch, bank;
};

inline double elevation(glm::dvec3 direction) {
    return std::atan2(direction.y, std::hypot(direction.x, direction.z));
}

inline Angles angles(const glm::dquat& q) {
    const glm::dvec3 nose = toWorld(q, {1, 0, 0});
    const glm::dvec3 right = toWorld(q, {0, 1, 0});
    const glm::dvec3 down = toWorld(q, {0, 0, 1});
    return {std::atan2(nose.x, -nose.z), elevation(nose), std::atan2(-right.y, -down.y)};
}

// Integrate the body angular velocity on the sphere instead of accumulating
// Euler angles. This remains continuous through vertical and inverted flight.
inline glm::dquat rotate(const glm::dquat& q, glm::dvec3 rates, double dt) {
    const double speed = glm::length(rates);
    if (speed == 0) return q;
    return glm::normalize(q * glm::angleAxis(speed * dt, rates / speed));
}
} // namespace sim::frames
