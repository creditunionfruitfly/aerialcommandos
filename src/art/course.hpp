#pragma once
#include "ballistics.hpp"

namespace art {
// Flight instruction cues only. They have no collision and never feed the simulation.
class Course {
    Prop channel,sonar,chevron,streamers,pulse;
    int checkpoint{-1},gate{-1};
    float sweep{};
    bool high{};
  public:
    void prepare(engine::stage::Stage& stage,int mission);
    void hide(engine::stage::Stage& stage);
    void place(engine::stage::Stage& stage,const sim::Encounter& fight,float lag,glm::vec3 eye);
};
} // namespace art
