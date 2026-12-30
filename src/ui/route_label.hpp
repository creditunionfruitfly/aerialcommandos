#pragma once
#include "sim/campaign.hpp"
#include <string>
#include <string_view>

namespace ui {
inline std::string_view coastAdvice(const sim::Encounter& f) {
    using Phase=sim::outbound::Phase;
    if(f.route.phase==Phase::wide)return "Round the outer marker to line up both decks.";
    if(f.route.phase==Phase::inlet)return "Racks safe. Follow the coast markers into the bay.";
    if(f.route.station+1==sim::outbound::stations(f))return "After this marker, turn north into the channel.";
    return "Follow the bay markers around the shoals.";
}

// The instrument and Continue must name the same route and station.
inline std::string routeLabel(int mission,sim::outbound::Phase phase,int station) {
    using Phase=sim::outbound::Phase;
    const auto here=[&](std::string name) {
        const int count=sim::outbound::stations(mission,phase);
        if(count>1)name+="  "+std::to_string(station+1)+"/"+std::to_string(count);
        return name;
    };
    switch(phase) {
    case Phase::trail:return "CALLER";
    case Phase::tail:return here("TAIL");
    case Phase::flock:return "PATROL";
    case Phase::fork:return "CHOOSE";
    case Phase::lakes:return here("LAKES");
    case Phase::marsh:return here("MARSH");
    case Phase::city:return here("CITY");
    case Phase::sweep:return here("SWEEP");
    case Phase::outer:return "OUTER PAIR";
    case Phase::breakAway:return "RUNNER";
    case Phase::lines:return "PICK LINE";
    case Phase::wide:return here("WIDE");
    case Phase::tight:return "TIGHT";
    case Phase::inlet:return here("COAST");
    case Phase::bay:return here("BAY");
    case Phase::arrived:
        if(mission==sim::campaign::barges)return "CHANNEL";
        if(mission==sim::campaign::swans)return "LAKE EOLA";
        if(mission==sim::campaign::precision)return "GATES";
        return "ESCORTS";
    case Phase::form:return "FORM UP";
    case Phase::bank:return here("BANK");
    case Phase::display:return "DISPLAY";
    case Phase::highPass:return here("HIGH");
    case Phase::lowPass:return here("LOW");
    case Phase::join:return here("ARC");
    case Phase::trim:return here("DESCENT");
    case Phase::search:return here("SONAR");
    case Phase::echoFork:return "CONTACTS";
    case Phase::north:return "NORTH";
    case Phase::south:return "SOUTH";
    case Phase::raceNorth:case Phase::raceSouth:return here("SCOUTS");
    case Phase::wakeNorth:case Phase::wakeSouth:return here("WAKE");
    case Phase::deep:return here("DEEP");
    case Phase::tank:case Phase::rack:case Phase::refillNorth:case Phase::refillSouth:return "JUICE BOX";
    case Phase::none:return "Departure";
    }
    return "Route checkpoint";
}
} // namespace ui
