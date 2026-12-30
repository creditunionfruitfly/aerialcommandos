#pragma once
#include "game/recorder.hpp"
#include "world/geo.hpp"
#include <engine/render/camera-shots.hpp>
#include <optional>

namespace game::dolly {
// Curves are drawn around a flight line, so the same Blender rail also
// handles a left-handed pass or a run started at a saved checkpoint.
class Track {
    using Rail=engine::camera::Rail;
    const Path* picked{};
    std::optional<Rail> rail;
    glm::vec3 anchor{},right{},aft{};
    glm::vec3 eye(const Rail& curve,glm::vec3 subject) const {
        const auto delta=subject-anchor;
        const auto station=curve.nearest({glm::dot(right,delta),delta.y,glm::dot(aft,delta)});
        const auto point=curve.at(station);
        return anchor+right*point.x+glm::vec3(0,point.y,0)+aft*point.z;
    }
    bool clear(const Rail& curve,const Recorder& recording,glm::vec3 origin) const {
        using namespace recorder_data;
        std::optional<glm::vec3> previous;
        for(const auto& frame:recording.samples()) {
            const auto jet=frame.jet.position+(frame.origin-origin);
            const auto at=eye(curve,jet)+origin;
            if(at.y < ::world::height(at.x,at.z)+ground_clearance_m||
               ::world::obstacle(at,jet+origin,rail_clearance_m)||
               (previous&&(glm::distance(*previous,at)>maximum_path_deviation_m||
                           ::world::obstacle(*previous,at,rail_clearance_m))))return false;
            previous=at;
        }
        return true;
    }
  public:
    bool choose(const Recorder& recording,glm::vec3 origin) {
        picked=nullptr;
        if(!recording.ready())return false;
        const auto at=recording.subject(origin);
        anchor=at.position;
        right={std::cos(at.heading),0,std::sin(at.heading)};
        aft={-right.z,0,right.x};
        const auto absolute=anchor+origin;
        const auto height=absolute.y-::world::height(absolute.x,absolute.z);
        const auto mission=recording.samples().front().fight.mission;
        for(const int number:{mission,0}) {
            float shortest=std::numeric_limits<float>::infinity();
            for(const auto& path:routes) {
                if(path.mission!=number||height<path.minimum||height>path.maximum)continue;
                const Rail candidate(path.points);
                const auto distance=glm::distance(anchor,eye(candidate,anchor));
                if(distance>=shortest||!clear(candidate,recording,origin))continue;
                picked=&path;
                shortest=distance;
            }
            if(picked) {
                rail.emplace(picked->points);
                return true;
            }
        }
        // No clear line from any camera. Leave the result screen in view.
        return false;
    }
    std::string_view name() const {return picked?picked->name:std::string_view{};}
    engine::camera::State shot(const sim::State& jet,bool steady) const {
        const engine::camera::Lens lens{.focal=picked->lens,.shutter=steady?0.f:shutter_deg};
        auto pose=engine::camera::look(eye(*rail,jet.position),jet.position,lens);
        pose.sight=jet.position;
        pose.focus=jet.position;
        pose.jumps=jet.discontinuities;
#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
        pose.sightVelocity=jet.velocity;
#endif
        return pose;
    }
};
} // namespace game::dolly
