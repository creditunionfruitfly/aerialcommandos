#pragma once
#include "campaign.hpp"

namespace sim::gulf {
using Phase=outbound::Phase;
int stations(Phase phase);
int scoutCount();
std::span<const campaign::Target> scouts(const Encounter& f);
glm::vec3 nextLeg(const Encounter& f);
float reach(const Encounter& f);
Encounter launch(State& jet,Phase phase,int station);
void advance(Encounter& f,State& jet,CombatInput input,const Environment& world,const Terrain& terrain);
} // namespace sim::gulf
