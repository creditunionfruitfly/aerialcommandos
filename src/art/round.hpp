#pragma once
#include "fruit_art.hpp"
#include "mounted.hpp"
#include "sim/combat.hpp"
#include "stations.hpp"
#include <algorithm>
#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <span>

namespace art {
inline std::span<const glm::vec3> stationPairs(sim::Jet jet) {
    switch(jet) {
    case sim::Jet::tangent: return stations::tangent;
    case sim::Jet::pulpWagon: return stations::pulpWagon;
    case sim::Jet::zephyrPeel: return stations::zephyrPeel;
    }
    return {};
}

inline glm::vec3 station(sim::Projectile::Release release) {
    const auto pairs=stationPairs(release.jet);
    if(release.rack<=0||std::size_t(release.rack)>pairs.size()*2)return glm::vec3(0.f);
    auto p=pairs[std::size_t(release.rack-1)/2];
    if(release.rack%2)p.x=-p.x;
    return p;
}

struct RoundPose {
    glm::vec3 position{};
    float age{}, released{};
};

// Use the exact flight interval of the displayed aircraft. Both the mesh
// and a camera riding it must see the same release from the same hardpoint.
inline RoundPose roundAt(const sim::Projectile& s,const glm::mat4& body,float lag) {
    using glm::vec3;
    namespace a=fruit_art;
    const float age=std::max(0.f,s.age-lag);
    const float released=glm::smoothstep(0.f,a::launch_s,age);
    auto p=s.position-s.velocity*std::min(s.age,lag);
    if(!s.enemy&&released<1.f) {
        vec3 offset(0.f);
        if(s.kind==sim::Shot::carrot)offset=a::muzzle;
        if(s.kind==sim::Shot::peel)offset.y=-a::peel_underside;
        if(s.release.rack) {
            offset=station(s.release);
            // A newly spawned round has no previous tick. The displayed
            // aircraft can still be several metres behind the simulation.
            if(!s.ticks)p=vec3(body[3]);
        }
        p+=glm::mat3(body)*offset*(1-released);
    }
    return {p,age,released};
}

inline glm::mat4 roundModel(const sim::Projectile& s,const glm::mat4& body,const RoundPose& pose) {
    constexpr glm::vec3 nose{0,0,-1};
    glm::quat turn{1,0,0,0};
    if(glm::dot(s.velocity,s.velocity)>0)turn=glm::quat(nose,glm::normalize(s.velocity));
    glm::vec3 scale{1};
    if(s.release.rack&&pose.released<1.f) {
        turn=glm::slerp(glm::quat_cast(glm::mat3(body)),turn,pose.released);
        if(s.kind==sim::Shot::missile) {
            constexpr auto r=mounted::missile_radius/fruit_art::missile_radius;
            constexpr auto l=mounted::missile_length/fruit_art::missile_length;
            scale=glm::mix(glm::vec3(r,r,l),glm::vec3(1),pose.released);
        }
    }
    auto at=glm::translate(glm::mat4(1),pose.position)*glm::mat4_cast(turn);
    if(s.kind==sim::Shot::peel||s.kind==sim::Shot::orange)at=glm::rotate(at,pose.age*fruit_art::spin,nose);
    return scale==glm::vec3(1)?at:glm::scale(at,scale);
}
} // namespace art
