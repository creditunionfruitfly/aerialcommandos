#include "world/geo.hpp"
#include "airfield.hpp"
#include "chart_palette.hpp"
#include "chart_settings.hpp"
#include "runway.hpp"
#include "skyway.hpp"
#include "world/tampa.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
} // namespace

int main() {
    const auto all = world::places();
    check(all.size() == world::points().size() + 1 && all.front().id == "fort-loofah", "Incomplete route list");
    for (const auto& point : world::points()) {
        bool found = false;
        for (const auto& theater : world::theaters()) {
            if (theater.id == point.theater) found = true;
            const auto local = world::local(point.point, theater.point, 17);
            const auto restored = world::projected(local, theater.point);
            check(local.y == 17 && (local.x > 0) == (point.point.east > theater.point.east) &&
                  (local.z > 0) == (point.point.north < theater.point.north), "Reversed theater coordinates");
            check(std::abs(restored.east - point.point.east) < 1e-8 &&
                  std::abs(restored.north - point.point.north) < 1e-8, "Projection drift");
        }
        check(found, "Missing theater");
    }
    for (const auto& item : all) {
        const auto p = item.position;
        const auto uv = world::mapUV(p);
        check(uv.x > 0 && uv.y > 0 && uv.x < 1 && uv.y < 1, "Place outside chart");
        const auto d = world::fromMap(uv) - p;
        check(std::hypot(d.x, d.z) < .125f, "Chart click misses place");
    }
    const auto bridge = world::tampa::bridge();
    check(world::protectedFlight(bridge.x, bridge.z), "Missing protection over the bridge");
    for (float sign : {-1.f, 1.f}) {
        check(world::protectedFlight(bridge.x, bridge.z + sign * skyway::quiet_radius_m),
              "Missing protection at approach boundary");
    }
    check(!world::protectedFlight(0, 0), "Training field inside the quiet area");
    const auto center = runway::center;
    const float edge = center.x + .5f * runway::width_m;
    check(world::onRunway(edge, center.z) && !world::onRunway(edge + .01f, center.z), "Incorrect runway width");
    check(world::height(center.x, center.z + runway::spawn_south_m) == center.y, "Ungrounded start");
    check(!world::onRunway(runway::approach.x, runway::approach.z), "Approach inside runway");
    for (int i = 0; i < int(airfield::segments); ++i) {
        const auto p = world::loofah::shore(2.f * std::numbers::pi_v<float> * float(i) / airfield::segments);
        check(std::abs(world::loofah::radius(p.x, p.y) - 1.f) < 1e-5f, "Shoreline mismatch");
        check(std::abs(world::height(p.x, p.y)) < .001f, "Shore does not meet water");
    }
    const glm::vec3 fore(0, 0, runway::length_m * .5f);
    check(!world::obstacle(center + fore, center - fore, runway::width_m * .5f), "Runway hit static scenery");
    check(world::blocked(center + fore, center - fore), "Ground contact lost");
    const auto tower = center + airfield::tower_base + glm::vec3(0, airfield::tower_height_m * .5f, 0);
    const glm::vec3 crossing(airfield::tower_span_m * 2, 0, 0);
    check(world::obstacle(tower - crossing, tower + crossing), "Swept crossing missed tower");
    check(!world::obstacle(tower - crossing, tower - crossing), "Distant point hit tower");
    const auto chart = world::chart();
    constexpr auto width = int(chart_settings::pixels);
    check(chart.size() == width * width * 4, "Chart size");
    const auto uv = world::mapUV(center);
    const auto texel = (int(uv.y * width) * width + int(uv.x * width)) * 4;
    check(chart[texel] == chart_palette::coast.r && chart[texel + 3] == 255, "Fort missing from chart");
    std::cout << all.size() << " chart locations, " << world::theaters().size() << " theater frames\n";
}
