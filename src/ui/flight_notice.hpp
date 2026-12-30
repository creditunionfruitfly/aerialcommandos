#pragma once
#include "display.hpp"

namespace ui {
// Only a confirmed save belongs in the instrument column. Keep the full
// error text and the priority of course and control warnings.
enum class FlightNotice { none, boundary, control, saved, error };
constexpr FlightNotice flightNotice(bool boundary,bool control,bool saveVisible,bool confirmed) {
    if(boundary)return FlightNotice::boundary;
    if(control)return FlightNotice::control;
    if(!saveVisible)return FlightNotice::none;
    return confirmed?FlightNotice::saved:FlightNotice::error;
}

inline constexpr auto savedRow=display::throttle_row+glm::vec3(0,display::throttle_height+display::status_gap,0);
} // namespace ui
