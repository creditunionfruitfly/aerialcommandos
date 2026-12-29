#pragma once
#include "sim/combat.hpp"
#include <engine/render/mesh.hpp>

namespace art {
engine::render::Scene projectile(sim::Shot kind);
engine::render::Scene confetti(unsigned seed);
engine::render::Scene puff();
} // namespace art
