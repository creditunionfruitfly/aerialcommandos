#pragma once
#include "sim/combat.hpp"
#include <engine/render/mesh.hpp>

namespace world::detail { struct Batch; }
namespace art {
void globe(world::detail::Batch&, glm::vec3 center, glm::vec3 radius, glm::vec3 colour);
engine::render::Scene projectile(sim::Shot kind);
engine::render::Scene confetti(unsigned seed);
engine::render::Scene puff();
} // namespace art
