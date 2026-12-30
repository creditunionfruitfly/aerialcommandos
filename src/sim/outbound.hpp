#pragma once
#include "combat.hpp"
#include <string_view>

namespace sim::outbound {
using Phase = Route::Phase;
constexpr bool active(const Encounter& f) {
    return f.route.phase!=Phase::none&&f.route.phase!=Phase::arrived;
}
bool guided(const Encounter& f);
float duration(int mission);
constexpr bool delivery(const Encounter& f) {
    const auto phase=f.route.phase;
    return phase==Phase::outer||phase==Phase::breakAway||phase==Phase::tight||
           (phase==Phase::wide&&f.route.station>0);
}
constexpr bool coastal(const Encounter& f) {
    return f.route.phase==Phase::inlet||f.route.phase==Phase::bay;
}
constexpr bool boats(const Encounter& f) {
    return f.route.phase==Phase::raceNorth||f.route.phase==Phase::raceSouth;
}
constexpr bool refill(const Encounter& f) {
    return f.route.phase==Phase::refillNorth||f.route.phase==Phase::refillSouth;
}
constexpr bool sonar(const Encounter& f) {
    const auto phase=f.route.phase;
    return phase==Phase::search||phase==Phase::echoFork||phase==Phase::north||phase==Phase::south||
           phase==Phase::wakeNorth||phase==Phase::wakeSouth||phase==Phase::deep;
}
constexpr bool pursuit(const Encounter& f) {
    return f.route.phase == Phase::trail || f.route.phase == Phase::tail;
}
constexpr bool patrol(const Encounter& f) { return f.route.phase == Phase::flock; }
std::string_view line(const Encounter& f);
int stations(int mission,Phase phase);
inline int stations(const Encounter& f) {return stations(f.mission,f.route.phase);}
glm::vec3 nextLeg(const Encounter& f);
float listeningRadius(const Encounter& f);
bool centered(const State& jet, const Encounter& f);
bool valid(int mission, int section, int station);
Encounter launch(State& jet, int mission, Phase phase, int station = 0);
void advance(Encounter& f, State& jet, CombatInput input, const Environment& env, const Terrain& terrain);
} // namespace sim::outbound
