#include "ui/flight_keys.hpp"

int main() {
    using ui::flightShortcut,ui::repairFlightKeys,ui::FlightKey;
    static_assert(flightShortcut("KeyP",false)=="Photo mode");
    static_assert(flightShortcut("KeyM",true)=="the Florida chart");
    static_assert(flightShortcut("F11",true)=="fullscreen");
    static_assert(flightShortcut("F11",false).empty());
    // Photo-only and menu-only controls are valid during flight.
    static_assert(flightShortcut("KeyH",true).empty());
    static_assert(flightShortcut("Enter",true).empty());
    static_assert(flightShortcut("Pad.east",true).empty());

    // Repair only the affected parts. Roll keeps a copy of the WASD
    // cross, so its unused W must not prevent restoring pitch.
    FlightKey profile[]={{"KeyP","KeyV"},{"KeyM","KeyW"},{"KeyW","KeyW"},
                         {"KeyI","ControlLeft"},{"KeyJ","KeyX"},{"F11","KeyF"}};
    if(!repairFlightKeys(profile,false)||profile[0].code!="KeyV"||profile[1].code!="KeyW"||
       profile[2].code!="KeyW"||profile[3].code!="KeyI"||profile[4].code!="KeyJ"||
       profile[5].code!="F11")return 1;
    if(repairFlightKeys(profile,false))return 2;
    if(!repairFlightKeys(profile,true)||profile[5].code!="KeyF"||repairFlightKeys(profile,true))return 3;

    // The former missile key is now the pilot's flare key. Giving it
    // back to the missile would silently displace a valid preference.
    FlightKey moved[]={{"KeyP","KeyV"},{"KeyV","KeyF"},{"KeyM","KeyG"},{"KeyG","KeyL"},
                       {"KeyA","KeyA"},{"KeyB","KeyB"}};
    if(!repairFlightKeys(moved,true)||moved[1].code!="KeyV"||moved[3].code!="KeyG"||
       moved[4].code!="KeyA"||moved[5].code!="KeyB")return 4;
    for(const auto& key:moved) {
        if(!flightShortcut(key.code,true).empty()||
            std::ranges::count(moved,key.code,&FlightKey::code)!=1)return 5;
    }
    return repairFlightKeys(moved,true)?6:0;
}
