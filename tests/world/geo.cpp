#include "world/geo.hpp"
#include "airfield.hpp"
#include "chart_palette.hpp"
#include "chart_settings.hpp"
#include "cladding.hpp"
#include "runway.hpp"
#include "skyway.hpp"
#include "world/crossing.hpp"
#include "world/skyline.hpp"
#include "world/eola.hpp"
#include "world/grove.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void skyline(glm::vec3 city, std::span<const world::urban::Building> lots, float reserve, float reference) {
    for (std::size_t i=0; i<lots.size(); ++i) {
        for (std::size_t j=0; j<i; ++j)
            check(!lots[i].touches(lots[j]), "Building lots overlap");
    }
    float top = 0;
    for (const auto& building : lots) {
        const auto roof = city + building.at({}, building.roof());
        const auto hit = world::raycast(roof + glm::vec3(0,1,0), {0,-1,0}, 2);
        check(hit && hit->normal.y > .99f && std::abs(hit->distance - 1) < .003f, "Roof ray missed");
        const auto a = city + building.at({-building.lot.size.x,0},building.roof() - 1);
        const auto b = city + building.at({building.lot.size.x,0},building.roof() - 1);
        check(world::obstacle(a,b), "Swept crossing missed building");
        check(!world::obstacle(roof + glm::vec3(0,1,0), roof + glm::vec3(0,5,0)), "Air over roof obstructed");
        check(glm::length(building.lot.center) + glm::length(building.lot.size) < reserve,
              "Building outside collision reserve");
        top = std::max(top, building.lot.height);
    }
    check(std::abs(top - reference*district::foot_m)<.001f, "Skyline reference height");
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
    const auto frame = world::tampa::section(0);
    const auto eye = bridge + glm::vec3(0, bridge_facts::height_m, 0);
    const auto deck = world::raycast(eye, {0, -1, 0}, bridge_facts::height_m);
    check(deck && deck->normal.y > .99f && deck->position.y > bridge_facts::clearance_m, "Deck ray missed");
    const auto underside = world::raycast(bridge + glm::vec3(0, 1, 0), {0,1,0}, bridge_facts::height_m);
    check(underside && std::abs(underside->position.y - bridge_facts::clearance_m) < .12f, "Channel clearance");
    const auto under = bridge + glm::vec3(0, bridge_facts::clearance_m * .5f, 0);
    const auto across = frame.right * bridge_layout::width_m;
    check(!world::obstacle(under - across, under + across), "Channel closed below span");
    const auto firstPier = world::tampa::section(-world::tampa::halfSpan);
    const auto secondPier = world::tampa::section(world::tampa::halfSpan);
    check(std::abs(glm::distance(firstPier.at, secondPier.at) - bridge_facts::main_span_m) < .05f, "Span length");
    for (const auto& pier : {firstPier, secondPier}) {
        const auto head = bridge + pier.site(0, bridge_facts::height_m - 1);
        check(world::obstacle(head - across, head + across), "Pylon missed");
        check(!world::obstacle(head - across + glm::vec3(0,2,0), head + across + glm::vec3(0,2,0)),
              "Air above pylon obstructed");
    }
    int cables = 0;
    world::tampa::stays([&](glm::vec3 a, glm::vec3 z) {
        const auto p = bridge + (a + z) * .5f;
        check(world::obstacle(p - frame.right, p + frame.right), "Stay absent from sweep");
        ++cables;
    });
    check(cables == int(bridge_layout::stay_count) * 4, "Incorrect stay count");
    for (const auto& field : world::tampa::stations()) {
        const auto p = field.at + bridge;
        check(world::protectedFlight(p.x, p.z), "Unprotected approach");
        check(std::abs(glm::dot(field.right, field.along)) < 1e-5f, "Invalid deck frame");
    }
    const auto city = world::tampa::city();
    const auto& lots = world::urban::downtown();
    skyline(city,lots,district::reserve_m,tampa_facts::tallest_ft);
    const auto& lake = world::urban::lakefront();
    skyline(world::eola::reference,lake,central::reserve_m,orlando_facts::tallest_ft);
    for (const auto& site : lake) {
        for (float x : {-.5f,.5f}) for (float z : {-.5f,.5f}) {
            const auto corner=site.at(site.lot.size*glm::vec2(x,z),0);
            const auto distance=world::eola::offset(world::detail::xz(corner));
            check(distance > central::park_clear_m,"Urban footprint extends into park");
        }
    }
    const auto& ridge = lots.front();
    const auto away = glm::vec2(.35f * ridge.lot.size.x, 0);
    const auto above = city + ridge.at(away, ridge.roof() - 1);
    check(!world::obstacle(above,above), "Peaked roof treated as a rectangular prism");
    const auto& forest = world::woodland::forest();
    const world::woodland::Grid vegetation(forest);
    const glm::vec3 high(0, 150, 0);
    check(!forest.trees.empty() && !forest.palms.empty(), "Forest plan is empty");
    for (const auto& tree : forest.trees) {
        const auto center = tree.base + glm::vec3(0, tree.height*canopy::shoulder, 0);
        check(world::obstacle(center,center), "Crown absent from terrain sweep");
        const auto hit = world::raycast(tree.base+high, {0,-1,0}, high.y);
        check(hit && hit->position.y >= center.y && hit->normal.y >= 0, "Overhead canopy ray missed");
    }
    for (const auto& palm : forest.palms) {
        const auto p = palm.trunk(.5f);
        check(world::obstacle(p,p), "Palm stem absent from sweep");
        check(world::obstacle(palm.crown(),palm.crown()), "Palm crown absent from sweep");
    }
    for (float offset : {-runway::width_m,0.f,runway::width_m}) {
        const glm::vec3 start(offset,runway::center.y,runway::approach.z);
        check(!vegetation.trace(start,{0,0,-1},runway::approach.z*2,runway::width_m),
              "Forest intrudes into the approach corridor");
    }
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
    const auto dish = center + cladding::dish + glm::vec3(0, cladding::dish_height_m, 0);
    check(world::obstacle(dish-crossing,dish+crossing), "Radio dish missed by sweep");
    const auto chart = world::chart();
    constexpr auto width = int(chart_settings::pixels);
    check(chart.size() == width * width * 4, "Chart size");
    const auto uv = world::mapUV(center);
    const auto texel = (int(uv.y * width) * width + int(uv.x * width)) * 4;
    check(chart[texel] == chart_palette::coast.r && chart[texel + 3] == 255, "Fort missing from chart");
    std::cout << all.size() << " chart locations, " << world::theaters().size() << " theater frames\n";
}
