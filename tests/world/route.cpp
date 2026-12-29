#include "assets.hpp"
#include "world/rings.hpp"
#include "world/stream.hpp"
#include "airfield.hpp"
#include "chart_settings.hpp"
#include "runway.hpp"
#include "tile_lod.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <glm/geometric.hpp>

namespace {
void require(bool ok, const char* text) {
    if (!ok) throw std::runtime_error(text);
}

void coverage(const world::Rings& rings, world::Projected position) {
    constexpr int extent = int(chart_settings::extent_m);
    std::size_t under = 0, live = 0;
    std::int64_t area = 0;
    for (const auto& patch : rings.patches()) {
        if (patch.step == 0) continue;
        require(patch.step >= int(tile_lod::near_spacing_m) && patch.step <= int(tile_lod::far_spacing_m),
                "Unexpected terrain spacing");
        require(patch.x >= 0 && patch.z >= 0 && patch.x + patch.width() <= extent && patch.z + patch.width() <= extent,
                "Terrain leaf outside fixed pool");
        ++live;
        area += std::int64_t(patch.width()) * patch.width();
        if (patch.contains(int(position.east), int(double(extent) - position.north))) ++under;
    }
    require(area == std::int64_t(extent) * extent && under == 1 && live == rings.count(),
            "Uncovered or overlapping flight path");
}

void queries() {
    const float altitude = 100;
    const auto hit = world::raycast({0, altitude, 0}, {0, -1, 0}, altitude);
    require(hit && std::abs(hit->position.y - runway::center.y) < .01f && hit->normal.y > .99f,
            "Runway ray did not meet wheel contact plane");
    require(!world::raycast({0, altitude, 0}, {0,1,0}, altitude), "An upward ray hit the runway");
    const auto roof = airfield::tower_base + glm::vec3(0, airfield::tower_height_m, 0);
    require(world::blocked(roof + glm::vec3(-50,0,0), roof + glm::vec3(50,0,0), 2), "Tower missed");
    require(!world::blocked({0, 8, -1000}, {0, 8, 1000}, 1), "Runway obstructed");
}

void dynamicDetail() {
    const auto initial = world::atlas().revision();
    for (const auto& item : world::storage::catalog()) {
        if (item.id != "skyway") continue;
        const auto bytes = read(world::test::directory() / item.filename(), item);
        world::storage::Reader reader;
        require(reader.begin(item, bytes), "Skyway header");
        while (reader.step() == world::storage::Progress::more) {}
        auto grid = reader.release();
        require(grid.photo.size() == std::size_t(item.cols * item.rows), "Aerial color missing");
        world::atlas().insert(std::move(grid));
        const world::Anchor* bridge = nullptr;
        for (const auto& poi : world::points()) if (poi.id == "sunshine-skyway") bridge = &poi;
        require(bridge && world::atlas().floor(bridge->point) < -1, "Missing channel beneath Skyway");
        const world::Projected border{double(item.west), double(item.north - item.rows * item.spacing / 2)};
        const auto x = world::atlas().sample(border);
        world::atlas().evict(item);
        const auto y = world::atlas().sample(border);
        require(std::abs(x.elevation - y.elevation) < .001f && glm::length(x.tint - y.tint) < .001f,
                "Parent and child levels do not meet at the outside edge");
    }
    require(world::atlas().revision() > initial, "No theater loaded");
}
} // namespace

int main() {
    queries();
    if (!world::test::available()) return 0;
    world::Stream stream;
    stream.load(world::test::directory());
    dynamicDetail();
    world::Rings rings;
    rings.reset(world::fort(), 0);
    glm::vec3 gateway{};
    for (const auto& p : world::places()) if (p.id == "sunshine-skyway") gateway = p.position;
    require(glm::length(gateway) > 0, "Skyway absent");
    // The README acceptance run is 200 km at 300 m/s. Overfly the crossing,
    // continue a little farther over open water, then return on the same line.
    constexpr float altitude = 320, speed = 300, hz = 60;
    constexpr int frames = int(200000.f * hz / speed);
    const auto direction = glm::normalize(glm::vec3(gateway.x, 0, gateway.z));
    const auto capacity = rings.patches().size();
    float maximum = 0;
    unsigned changes = 0;
    for (int i = 0; i <= frames*2; ++i) {
        const float distance = float(i <= frames ? i : frames * 2 - i) * speed / hz;
        const auto position = direction * distance + glm::vec3(0, altitude, 0);
        const auto point = world::projected(position, world::fort());
        stream.update(point);
        if (rings.advance(point, altitude)) ++changes;
        coverage(rings, point);
        require(rings.patches().size() == capacity, "Pool resized during flight");
        const float height = world::height(position.x, position.z);
        require(std::isfinite(height) && height >= 0 && height < altitude, "Invalid terrain under the aircraft");
        maximum = std::max(maximum, height);
    }
    require(maximum > runway::center.y && changes > 0, "Detail transition missing");
    require(world::streaming().misses == 0 && world::streaming().resident > 1 &&
            world::streaming().resident <= unsigned(tile_lod::resident_regions + tile_lod::resident_theaters) + 1,
            "Streaming failure or cache over budget");
    std::cout << frames*2 << " ticks at 300 m/s, " << changes << " transitions, " << capacity
              << " slots, tallest ground " << maximum << " m, " << world::streaming().misses << " misses\n";
}
