#pragma once
#include "art/ballistics.hpp"
#include "game/gags.hpp"

namespace art {
// Preserve the default light layer. Bit two is also used to filter the live inset.
inline constexpr unsigned portraitLayer=1u<<1;
class Pellets {
    std::array<Prop,std::size_t(gesture::pellets)> beads{};
  public:
    void load(engine::stage::Stage& stage);
    void place(engine::stage::Stage& stage,const game::Gesture& action,const glm::mat4& jet);
};
} // namespace art
