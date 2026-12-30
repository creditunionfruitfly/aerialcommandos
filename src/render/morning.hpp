#pragma once
#include "morning_settings.hpp"
#include "world/geo.hpp"
#include <engine/render/open-sky.hpp>

namespace daylight_sky {
// Clear morning over the turquoise coast, with a few sunlit puffs above the haze.
// The sky follows the aircraft, including across shifts in the local scene.
// Pausing a flight or orbiting the camera in Photo holds the light still.
inline engine::render::OpenSky morning(glm::vec3 jet, glm::vec3 origin, double seconds,
                                       engine::render::SkyTier tier) {
    namespace cfg = morning_settings;
    using namespace engine::render;
    const auto point = world::projected(glm::dvec3(jet) + glm::dvec3(origin), world::fort());
    const auto site = world::geographic(point);
    OpenSky sky;
    sky.tier = tier;
    placeSky(sky, {.latitude = site.latitude, .longitude = site.longitude},
             {.year = int(cfg::year), .month = int(cfg::month), .day = int(cfg::day),
              .hour = cfg::hour_utc + seconds / 3600.});
    sky.air.visibility = cfg::visibility_m;
    sky.air.hazeSize = cfg::haze_microns;
    sky.highClouds.cirrus = cfg::cirrus;
    sky.clouds.cover = cfg::cover;
    sky.clouds.height = cfg::base_m;
    sky.clouds.thickness = cfg::depth_m;
    sky.clouds.wind = {cfg::wind_east_mps, cfg::wind_south_mps};
    sky.clouds.seed = unsigned(cfg::seed);
    sky.time = seconds;
    sky.driftX = seconds * sky.clouds.wind.x - origin.x;
    sky.driftZ = seconds * sky.clouds.wind.y - origin.z;
    return sky;
}
} // namespace daylight_sky
