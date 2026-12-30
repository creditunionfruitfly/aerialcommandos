#pragma once
#include "display.hpp"
#include "handling.hpp"
#include <cmath>
#include <string>

namespace ui {
// Only used on final, after both levers and surfaces have settled.
inline std::string simFinal(float speed,bool metric,const std::string& idle,const std::string& brakes) {
    const auto target=handling::approach_mps*(metric?1.f:display::seconds_per_hour/display::metres_per_nm);
    const auto label=std::to_string(std::lround(target))+(metric?" m/s":" kt");
    if(speed>handling::touchdown_max_mps)
        return "Gear and flaps down. Slow toward "+label+" with "+idle+" and "+brakes+".";
    return "Gear and flaps down. Track the runway at "+label+". Ease the nose up to land.";
}
} // namespace ui
