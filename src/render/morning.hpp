#pragma once
#include "render/daylight.hpp"
#include <engine/device/pipeline.hpp>
#include <engine/render/open-sky.hpp>

namespace daylight_sky {
// One atmospheric light drives the aircraft, scenery, sky and reflections.
// Free Flight, briefings and practice share the Wet Feet morning.
inline engine::render::OpenSky morning(glm::vec3 jet, glm::vec3 origin, double seconds,
                                       engine::render::SkyTier tier, int mission = 0) {
    using namespace engine::render;
    const auto [air, cloud, site, hour, driftX, driftZ] = at(jet, origin, seconds, mission, tier == SkyTier::low);
    OpenSky sky;
    sky.tier = tier;
    placeSky(sky, {.latitude = site.latitude, .longitude = site.longitude},
             {.year = air.year, .month = air.month, .day = air.day, .hour = hour});
    sky.air.visibility = air.visibility_m;
    sky.air.hazeSize = air.haze_microns;
    sky.air.hazeHeight = air.haze_height_m;
    sky.air.hazeSlope = air.haze_slope;
    sky.highClouds.cirrus = air.cirrus;
    sky.clouds.cover = cloud.cover;
    sky.clouds.height = cloud.base_m;
    sky.clouds.thickness = cloud.depth_m;
    sky.clouds.groups = cloud.groups;
    sky.clouds.size = cloud.size;
    sky.clouds.ragged = cloud.ragged;
    sky.clouds.shear = cloud.shear;
    sky.clouds.wind = {cloud.wind_east_mps, cloud.wind_south_mps};
    sky.clouds.seed = cloud.seed;
    sky.look.silver = air.silver;
    sky.look.dusk = air.dusk;
    sky.look.horizonGlow = air.horizon_glow;
    sky.time = seconds;
    sky.driftX = driftX;
    sky.driftZ = driftZ;
    return sky;
}

// Apply before the photo meter freezes the current gain.
inline void expose(engine::gpu::Effects& effects, engine::gpu::Lighting& light, int mission) {
    const auto& air = departure(mission);
    if (effects.exposure.mode == engine::gpu::ExposureMode::automatic)
        effects.exposure.compensation += air.auto_ev;
    else
        light.exposure *= air.manual_gain;
}
} // namespace daylight_sky
