#pragma once
#include "combat.hpp"

namespace sim::play {
constexpr int ticks(float seconds) { return static_cast<int>(seconds * easy::tick_hz + .5f); }
constexpr auto& slot(auto& pool, int i) { return pool[static_cast<std::size_t>(i)]; }
constexpr int count(auto& pool) { return static_cast<int>(pool.size()); }
inline void emit(Encounter& f, Cue cue, glm::vec3 at, int subject = -1, float speed = 0) {
    if (f.eventCount < count(f.events)) slot(f.events, f.eventCount++) = {cue, at, subject, speed};
}

void supply(Encounter& f, Jet jet);
void service(Encounter& f, State& player);
void populate(Encounter& f);
void pilots(Encounter& f, const State& player, const Environment& world, const Terrain& terrain);
void inflatables(Encounter& f, const Environment& world, const Terrain& terrain);
void fire(Encounter& f, State& player, const CombatInput& input,
          const Environment& world, const Terrain& terrain);
void damage(Encounter& f, State& player, Shot cause);
void mission(Encounter& f, const State& player, const Environment& world);
void bottle(Encounter& f, const State& player, bool order);
Vessel inflatable(Kind kind, glm::vec3 position, float size, bool hidden = false);
int spawn(Encounter& f, Shot kind, glm::vec3 position, glm::vec3 velocity, int target = -1, bool enemy = false);
bool hit(Encounter& f, Shot kind, glm::vec3 from, glm::vec3 to, float reach);
bool crosses(glm::vec3 start, glm::vec3 end, float reach);
} // namespace sim::play
