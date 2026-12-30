#pragma once
#include "campaign.hpp"

namespace sim::tide {
using Phase=outbound::Phase;
int stations(Phase phase);
std::span<const campaign::Target> convoy(const Encounter& f);
glm::vec3 nextLeg(const Encounter& f);
bool topUp(const Encounter& f);
Encounter launch(State& jet,Phase phase,int station);
void advance(Encounter& f,State& jet,CombatInput input,const Environment& env,const Terrain& terrain);
} // namespace sim::tide
