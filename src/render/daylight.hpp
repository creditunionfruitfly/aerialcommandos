#pragma once
#include "world/geo.hpp"
#include <iterator>

namespace daylight_sky {
struct Departure {
    int year, month, day;
    double hour_utc;
    unsigned seed;
    float visibility_m, haze_microns, haze_height_m, haze_slope, cirrus;
    float cover, base_m, depth_m, groups, size, ragged, shear, wind_east_mps, wind_south_mps;
    float silver, dusk, horizon_glow, manual_gain, auto_ev;
};

inline constexpr Departure departures[] = {
#include "departures.inc"
};

constexpr const Departure& departure(int mission) {
    return mission > 0 && mission <= int(std::size(departures)) ? departures[mission-1] : departures[0];
}

struct Almanac {
    const Departure& air;
    const Departure& cloud;
    world::Geographic site;
    double hour, driftX, driftZ;
};

// Use the displayed simulation clock. Orbiting a paused photo holds even the
// cloud phases still. A shift moves the whole cloud field with the scenery.
inline Almanac at(glm::vec3 jet, glm::vec3 origin, double seconds, int mission, bool low) {
    const auto point = world::projected(glm::dvec3(jet) + glm::dvec3(origin), world::fort());
    const auto& air = departure(mission);
    // A weather blend would double the low-cloud draw during the opening pass
    // after each briefing. Keep one field here while the high sky changes.
    const auto& cloud = low ? departure(0) : air;
    return {air, cloud, world::geographic(point), air.hour_utc + seconds / 3600.,
            seconds * cloud.wind_east_mps - origin.x, seconds * cloud.wind_south_mps - origin.z};
}
} // namespace daylight_sky
