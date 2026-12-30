#pragma once
#include "sim/campaign.hpp"
#include "duck_data.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace art::formation {
inline constexpr float swanRadius=sim::campaign::plan(sim::campaign::swans).beats.front().wave.front().radius;

inline bool visible(const sim::Vessel& v) {
    return v.active && (!v.hidden || v.kind==sim::Kind::duck || v.kind==sim::Kind::guide);
}
inline bool crown(const sim::Vessel& v) {
    return v.kind==sim::Kind::swan && v.hull.front().radius>swanRadius;
}
inline float scale(const sim::Vessel& v) {
    if(v.kind==sim::Kind::duck)return v.hull.front().radius/duck_data::body_m;
    if(v.kind==sim::Kind::swan)return v.hull.front().radius/swanRadius;
    return 1;
}
// The pack pivot is the center of the pressurized hull, including the current
// wave sample or reveal offset. All three chamber anchors move in this frame.
inline glm::mat4 pose(const sim::Vessel& v,float lag) {
    auto at=glm::translate(glm::mat4(1),v.position-v.velocity*lag);
    at=glm::rotate(at,-v.heading,{0,1,0});
    at=glm::rotate(at,v.pitch,{1,0,0});
    return glm::rotate(at,-v.bank,{0,0,1});
}

// Unit corners (-1,-1) and (1,1) land on the edges of the scored opening.
inline glm::mat4 gate(const sim::Encounter& f) {
    const auto& bounds=sim::campaign::gate(f);
    const auto right=sim::campaign::courseVector(f.mission,{1,0,0});
    const auto back=sim::campaign::courseVector(f.mission,{0,0,1});
    return {glm::vec4(right*bounds.halfWidth,0),glm::vec4(0,bounds.halfHeight,0,0),
            glm::vec4(back,0),glm::vec4(f.hud.waypoint,1)};
}
} // namespace art::formation
