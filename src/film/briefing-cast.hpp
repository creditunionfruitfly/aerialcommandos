#pragma once
#include "brief_survey.hpp"
#include "handling.hpp"
#include "sim/combat.hpp"
#include <string_view>

namespace film {
struct BriefingCast {
    bool aircraft=true, officer=true, tanker=true;
    bool operator==(const BriefingCast&) const = default;
};

// A resize outside the survey, a different departure or a new shot
// gets the full cast on that same frame.
inline BriefingCast briefingCast(std::string_view shot, double aspect, const sim::State& pilot,
                                 const sim::Encounter& fight, glm::vec3 origin) {
    namespace b=brief_survey;
    if(!(aspect*b::min_height>=b::min_width && aspect*b::max_height<=b::max_width) ||
       !fight.campaign || fight.beat!=sim::Beat::departure || fight.ticks || fight.juiceBox!=b::tanker ||
       origin!=glm::vec3(0.f) || pilot.position!=b::jet || !pilot.grounded || pilot.ticks ||
       pilot.bailed || pilot.gear!=1 || pilot.flaps!=handling::takeoff_flaps || pilot.throttle!=0 ||
       pilot.heading!=0 || pilot.pitch!=0 || pilot.bank!=0)return {};
    if(pilot.jet!=sim::Jet::tangent && pilot.jet!=sim::Jet::pulpWagon && pilot.jet!=sim::Jet::zephyrPeel)return {};
    if(shot=="B01_Step")return {.tanker=false}; // The wing remains behind the steps.
    if(shot=="B02_Call")return {.officer=false,.tanker=false};
    if(shot=="B03_Name")return {.aircraft=false,.tanker=false};
    return {};
}
} // namespace film
