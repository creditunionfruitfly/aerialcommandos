#pragma once
#include "sim/combat.hpp"
#include "gesture.hpp"
#include <glm/gtc/quaternion.hpp>

namespace game {
// Jet-local metres and rotations from the bind pose. The flight model never reads a pose.
struct Gesture {
    glm::vec3 bottle{},lidOffset{};
    glm::quat lid{1,0,0,0};
    glm::quat twist{1,0,0,0}, shoulder{1,0,0,0}, elbow{1,0,0,0}, wrist{1,0,0,0}, head{1,0,0,0};
    float strength{},jaw{},cap{},fill=1,cheeks{},wink{},fold{},smile{};
    float ear{},eyes{},lidScale=1;
    bool boss{};
    std::array<float,4> throat{};
    std::array<glm::vec3,std::size_t(gesture::pellets)> pellets{};
    std::array<bool,std::size_t(gesture::pellets)> loose{};
};
// Preflight keeps his cheeks full through the answer. The idle variants use the empty bottle.
Gesture gestureAt(const sim::Bottle& action, bool preflight=false, float answer=0);
Gesture bossGesture(float seconds);
} // namespace game
