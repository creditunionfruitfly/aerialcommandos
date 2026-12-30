#pragma once
#include "combat.hpp"
#include <string_view>

namespace sim::outbound {
using Phase = Route::Phase;
constexpr bool active(const Encounter& f) {
    return f.route.phase > Phase::none && f.route.phase < Phase::arrived;
}
constexpr bool pursuit(const Encounter& f) {
    return f.route.phase == Phase::trail || f.route.phase == Phase::tail;
}
constexpr bool patrol(const Encounter& f) { return f.route.phase == Phase::flock; }
std::string_view line(const Encounter& f);
int stations(const Encounter& f);
glm::vec3 nextLeg(const Encounter& f);
float listeningRadius(const Encounter& f);
bool centered(const State& jet, const Encounter& f);
bool valid(int section, int station);
Encounter launch(State& jet, Phase phase, int station = 0);
void advance(Encounter& f, State& jet, CombatInput input, const Environment& env, const Terrain& terrain);
} // namespace sim::outbound
