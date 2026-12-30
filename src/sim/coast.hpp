#pragma once
#include "campaign.hpp"

namespace sim::coast {
using Phase=outbound::Phase;
int stations(Phase phase);
glm::vec3 nextLeg(const Encounter& f);
bool bankBonus(const Encounter& f);

struct Approach {
    float bearing, remaining, crossing;
};
Approach approach(const State& jet,const Encounter& f);
float sensitivity(const State& jet,const Encounter& f);
Input controls(const State& jet,const Encounter& f,Input raw);
int points(const Encounter& f);
Encounter launch(State& jet,Phase phase,int station);
void advance(Encounter& f,const State& jet,bool change,glm::vec3 origin);
} // namespace sim::coast
