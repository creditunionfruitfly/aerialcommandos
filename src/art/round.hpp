#pragma once
#include "fruit_art.hpp"
#include "sim/combat.hpp"
#include <algorithm>
#include <glm/common.hpp>
#include <glm/mat3x3.hpp>

namespace art {
struct RoundPose {
    glm::vec3 position{};
    float age{};
};

// Use the exact flight interval of the displayed aircraft. Both the mesh
// and a camera riding it must see the same release from the same hardpoint.
inline RoundPose roundAt(const sim::Projectile& s,const glm::mat3& body,float lag) {
    using glm::vec3;
    namespace a=fruit_art;
    constexpr vec3 up{0,1,0};
    const float age=std::max(0.f,s.age-lag);
    // Ease released stores away from their hardpoints into the simulated path.
    vec3 offset{};
    if(!s.enemy) {
        if(s.kind==sim::Shot::carrot)offset=a::muzzle;
        if(s.kind==sim::Shot::orange)offset=-up*a::orange_underside;
        if(s.kind==sim::Shot::missile)offset=a::missile_sling;
        if(s.kind==sim::Shot::peel)offset=-up*a::peel_underside;
    }
    const auto p=s.position-s.velocity*std::min(s.age,lag)+
        body*offset*(1-glm::smoothstep(0.f,a::launch_s,age));
    return {p,age};
}
} // namespace art
