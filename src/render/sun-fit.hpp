#pragma once
#include "sun_data.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace raster {
// Changing the shadow options invalidates lighting history, even for a
// fraction of a metre in a bank. Measure drift from the last accepted fit.
class SunFit {
    std::optional<float> altitude;
  public:
    void reset() { altitude.reset(); }

    float scale(float height,bool closeUp) {
        if(closeUp) {
            reset();
            return 1.f;
        }
        const float target=std::clamp(height,0.f,sun_data::ceiling_m);
        if(!altitude||target==0.f||target==sun_data::ceiling_m||
           std::abs(target-*altitude)>sun_data::fit_tolerance_m)
            altitude=target;
        return *altitude/sun_data::ceiling_m;
    }
};
} // namespace raster
