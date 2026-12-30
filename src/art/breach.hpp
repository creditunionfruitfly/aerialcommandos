#pragma once
#include "ballistics.hpp"

namespace art {
// The submerged return belongs to Big Peel. The live rise and shot replay
// supply every time and position, including when a paused camera moves.
class Breach {
    Prop echo,bubbles,curtain;
  public:
    void prepare(engine::stage::Stage& stage);
    void place(engine::stage::Stage& stage,const sim::Encounter& fight,glm::vec3 origin,float lag);
    void hide(engine::stage::Stage& stage);
};
} // namespace art
