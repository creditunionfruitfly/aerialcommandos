#include "assets.hpp"
#include "world/publication.hpp"
#include "world/skyline.hpp"
#include "world/tampa.hpp"
#include "world/stream.hpp"
#include "world/spring.hpp"
#include "airfield.hpp"
#include "chart_settings.hpp"
#include "runway.hpp"
#include "tile_lod.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numbers>
#include <span>
#include <stdexcept>
#include <thread>
#include <vector>
#include <glm/geometric.hpp>

namespace {
void require(bool ok, const char* text) {
    if (!ok) throw std::runtime_error(text);
}

// Bounds and total area alone can hide a remote gap paired with an equal
// overlap. Check every initial rectangle, then every footprint that changed.
// The remaining pairs were already disjoint on the previous frame.
void disjoint(std::span<const world::Patch> patches, std::span<const world::Patch> previous = {}) {
    require(previous.empty() || patches.size() == previous.size(), "Tile pool changed size");
    for (std::size_t i = 0; i < patches.size(); ++i) {
        const auto& p = patches[i];
        if (!p.step) continue;
        if (!previous.empty()) {
            const auto& old = previous[i];
            if (old.x == p.x && old.z == p.z && old.step == p.step) continue;
        }
        for (const auto& q : patches) {
            if (&p == &q || !q.step) continue;
            require(p.x + p.width() <= q.x || q.x + q.width() <= p.x ||
                    p.z + p.width() <= q.z || q.z + q.width() <= p.z,
                    "Overlapping terrain leaves");
        }
    }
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

void spring() {
    const auto center = coasts::spring;
    namespace b = bath;
    require(world::height(center.x,center.z) == 0, "Pool covered by land");
    const auto where = world::projected(center,world::fort());
    require(world::atlas().floor(where) <= -b::depth_m, "Basin floor blocked");
    require(world::height(center.x + b::basin_m.x*2,center.z) == b::coping_m, "Missing wet coping");
    const auto above = glm::vec3(0,b::span_m.y*2,0);
    const auto roof = world::raycast(center+b::gallery+above,-above,above.y);
    require(roof && roof->position.y > b::span_m.y, "Shelter ridge missed");
    const auto pool = world::raycast(center+above,-above,above.y);
    require(pool && std::abs(pool->position.y) < .001f, "Pool opening blocked");
    const auto pier = center+world::spring::board(b::pier_end_m*.5f);
    require(world::obstacle(pier-above,pier+above), "Boardwalk rails absent");
}

// Regression for the continuous light band seen from the departure camera.
// The original 360 samples were all the same tint at the shore and the
// floor varied by only 0.35 m at a distance of 50 m from the island.
void shoreline() {
    constexpr int samples = 360;
    float shallow = 100, deep = 0, dark = 1, light = 0;
    for (int i = 0; i < samples; ++i) {
        const auto edge = world::loofah::shore(float(i) * 2 * std::numbers::pi_v<float> / samples);
        const auto direction = glm::normalize(edge);
        for (float offset : {0.f, 15.f, 50.f, 80.f, 140.f, 226.f}) {
            const auto p = edge + direction * offset;
            const auto place = world::projected({p.x, 0, p.y}, world::fort());
            const auto ground = world::atlas().sample(place);
            require(ground.elevation < 0 && std::abs(world::atlas().floor(place) - ground.elevation) < .001f,
                    "Fort shelf mismatch or exposed lake floor");
            if (offset == 0) {
                dark = std::min(dark, ground.tint.r);
                light = std::max(light, ground.tint.r);
            } else if (offset == 50) {
                shallow = std::min(shallow, -ground.elevation);
                deep = std::max(deep, -ground.elevation);
            }
        }
    }
    require(light > 2 * dark && deep - shallow > 1.5f, "Continuous beach band around the island");
    std::cout << "Fort bottom at 50 m offshore ranges from " << shallow << " to " << deep << " m\n";
}

// The atlas revision also counts evictions. A replacement should register
// one arrival in the timing trace, even when the resident count is unchanged.
void advanceStream(world::Stream& stream, world::Projected eye) {
    const auto& cache = world::streaming();
    const auto revision = world::atlas().revision();
    const auto sequence = cache.tileRevision;
    const auto key = cache.acceptedTile, reading = cache.activeTile;
    stream.update(eye);
    require(cache.pending == unsigned(!cache.activeTile.empty()), "Missing or stale request key");
    require(cache.resident == world::atlas().size(), "Stale resident count");
    if (revision == world::atlas().revision()) {
        require(cache.tileRevision == sequence && cache.acceptedTile == key, "Spurious arrival");
        return;
    }
    require(cache.tileRevision == sequence + 1 && !cache.pending && cache.acceptedTile == reading,
            "Grid arrival missing or counted twice");
    const auto catalog = world::storage::catalog();
    const auto found = std::ranges::find(catalog, reading, &world::storage::Spec::id);
    require(found != catalog.end() && world::atlas().contains(*found), "Arrival absent from atlas");
}

// A late response to a chart jump is neither an admission nor a miss.
// The same grid should remain eligible for a second request immediately.
void lateResponse(world::Stream& stream, world::Projected away) {
    const auto& cache = world::streaming();
    std::string_view previous;
    for (int attempt = 0; attempt < 2; ++attempt) {
        advanceStream(stream,away);
        require(cache.pending && (!attempt || cache.activeTile == previous), "Away request or retry failed");
        previous = cache.activeTile;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (cache.pending && std::chrono::steady_clock::now() < deadline) {
            advanceStream(stream,world::fort());
            std::this_thread::yield();
        }
        require(!cache.pending && !cache.misses && cache.tileRevision == 1, "Late read displaced local terrain");
    }
}

void initialGround(world::Stream& stream) {
    const auto& cache = world::streaming();
    const auto spawn = runway::center + glm::vec3{0,runway::wheel_height_m,runway::spawn_south_m};
    const auto eye = world::projected(spawn,world::fort());
    require(!stream.drain(eye) && !cache.pending, "Idle warmup selected a grid");
    advanceStream(stream,world::fort());
    const auto first = cache.activeTile;
    require(!first.empty(), "Initial grid request missing");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (cache.pending && std::chrono::steady_clock::now() < deadline) {
        require(cache.activeTile == first && stream.drain(eye), "Warmup replaced its request");
        std::this_thread::yield();
    }
    require(!cache.pending && !cache.misses && cache.tileRevision == 2 && cache.acceptedTile == first,
            "Initial request did not finish");
    require(!stream.drain(eye) && !cache.pending, "Warmup requested another grid");
}

void dynamicDetail() {
    const auto initial = world::atlas().revision();
    for (const auto& item : world::storage::catalog()) {
        if (item.id != "skyway" && item.id != "tampa") continue;
        const auto bytes = read(world::test::directory() / item.filename(), item);
        world::storage::Reader reader;
        require(reader.begin(item, bytes), "Theater header");
        while (reader.step() == world::storage::Progress::more) {}
        auto grid = reader.release();
        require(grid.photo.size() == std::size_t(item.cols * item.rows), "Aerial color missing");
        // The third test patch is just beyond the blend margin. A hanging
        // vertex on the coarser edge still samples the changed area.
        const int z=int(chart_settings::extent_m)-item.north;
        const int edge=item.east()+int(tile_lod::theater_blend_m);
        const int s=item.spacing;
        std::vector<world::Patch> region{
            {item.west,z,s}, {edge-s,z,s}, {edge+s,z,s,{4*s,4*s,4*s,4*s}},
            {item.west,z+int(tile_lod::patch_cells)*s,s}, {edge+8*s,z,s}, {}
        };
        world::Publication edits;
        edits.reset(region.size());
        const int half=int(tile_lod::patch_cells)/2;
        const auto eye=region[3].point(half,half);
        const auto inspect=[&] {
            std::array<bool,4> expected{};
            double previous=-1;
            for (;;) {
                const auto batch=edits.updates(region,region,false,eye);
                if (batch.empty()) break;
                require(batch.size()<=std::size_t(tile_lod::uploads_per_frame), "Over-budget static updates");
                for (auto slot : batch) {
                    require(slot<expected.size() && !expected[slot], "Repeated or unrelated terrain update");
                    const auto at=region[slot].point(half,half);
                    const double distance=std::hypot(eye.east-at.east,eye.north-at.north);
                    require(distance>=previous, "Distant patches refreshed before the flight corridor");
                    previous=distance;
                    expected[slot]=true;
                }
            }
            require(std::ranges::all_of(expected,[](bool done){ return done; }), "Missing grid or edge refresh");
        };
        require(edits.updates(region,region,false,eye).empty(), "Idle terrain refreshed");

        world::atlas().insert(std::move(grid));
        inspect();
        if (item.id == "tampa") {
            for (const auto& building : world::urban::downtown()) {
                world::urban::tiers(building, [&](const auto& tier) {
                    if (tier.low != district::foundation_m) return;
                    for (int i = 0; i < tier.sides(); ++i) {
                        const auto p = world::tampa::city() + tier.corner(i, false);
                        require(world::height(p.x, p.z) > 0, "Building intersects channel");
                    }
                });
            }
            world::atlas().evict(item);
            inspect();
            continue;
        }
        const world::Anchor* bridge = nullptr;
        for (const auto& poi : world::points()) if (poi.id == "sunshine-skyway") bridge = &poi;
        require(bridge && world::atlas().floor(bridge->point) < -1, "Missing channel beneath Skyway");
        const world::Projected border{double(item.west), double(item.north - item.rows * item.spacing / 2)};
        const auto x = world::atlas().sample(border);
        world::atlas().evict(item);
        inspect();
        const auto y = world::atlas().sample(border);
        require(std::abs(x.elevation - y.elevation) < .001f && glm::length(x.tint - y.tint) < .001f &&
                glm::length(x.layers-y.layers) < .001f, "Parent and child levels do not meet at the outside edge");
    }
    require(world::atlas().revision() > initial, "No theater loaded");
}
#if CAPY_WORLD_PAGES
void delivery() {
    using namespace world::storage;
    const auto tiles = catalog();
    const auto load = [&](const Spec& spec) {
        const auto data = read(world::test::directory() / spec.filename(), spec);
        Reader decoder;
        require(decoder.begin(spec, data), "Missing P2 fixture");
        while (decoder.step() == Progress::more) {}
        require(decoder.step() == Progress::complete, "Invalid tile fixture");
        return decoder.release();
    };
    const auto find = [&](std::string_view name) -> const Spec& {
        for (const auto& t : tiles) if (t.id == name) return t;
        throw std::runtime_error("Missing theater neighbor");
    };
    const auto& west = find("skyway");
    const auto& east = find("lower-bay");
    auto& atlas = world::atlas();
    atlas.insert(load(west));
    const auto revision = atlas.revision();
    require(atlas.request(east), "Failed to queue neighbor");
    atlas.cancel();
    require(atlas.size() == 2 && atlas.revision() == revision, "Canceled read retired parent");

    auto damaged = load(east);
    // Preserve every height but change a photo texel on the common west edge.
    damaged.photo.front() ^= 1;
    auto result = Progress::invalid;
    require(atlas.request(east), "Rejected replacement after cancellation");
    result = atlas.stage(std::move(damaged));
    require(result == Progress::more, "Admission should be incremental");
    while (result == Progress::more) result = atlas.advance();
    require(result == Progress::invalid && !atlas.contains(east) && atlas.contains(west) &&
            atlas.revision() == revision, "Mismatched picture edge was admitted");

    require(atlas.request(east), "Retry refused");
    result = atlas.stage(load(east));
    while (result == Progress::more) {
        require(!atlas.contains(east), "Partially checked tile is visible");
        result = atlas.advance();
    }
    require(result == Progress::complete && atlas.size() == 3 && atlas.contains(east),
            "Matched neighbor missing after retry");
    const world::Projected edge{double(east.west), .5 * double(east.north + east.south())};
    require(std::abs(atlas.sample(edge).elevation - atlas.floor(edge)) < .0001f,
            "Render/collision disagreement at theater edge");
    atlas.evict(east);
    atlas.evict(west);
    std::cout << "P2 cancellation, packed edge rejection, retry and publication passed\n";
}
#endif
} // namespace

int main() {
    queries();
    if (!world::test::available()) return 0;
    world::Stream stream;
    stream.load(world::test::directory());
    const auto& cache = world::streaming();
    require(cache.tileRevision == 1 && cache.resident == 1 && !cache.pending &&
            cache.acceptedTile == world::storage::catalog().front().id && cache.activeTile.empty(),
            "Only the statewide base should load at startup");
    shoreline();
    spring();
    dynamicDetail();
#if CAPY_WORLD_PAGES
    delivery();
#endif
    world::Rings rings;
    rings.reset(world::fort(), 0);
    glm::vec3 gateway{};
    for (const auto& p : world::places()) if (p.id == "sunshine-skyway") gateway = p.position;
    require(glm::length(gateway) > 0, "Skyway absent");
    lateResponse(stream, world::projected(gateway, world::fort()));
    initialGround(stream);
    // The README acceptance run is 200 km at 300 m/s. Overfly the crossing,
    // continue a little farther over open water, then return on the same line.
    constexpr float altitude = 320, speed = 300, hz = 60;
    constexpr int frames = int(200000.f * hz / speed);
    const auto direction = glm::normalize(glm::vec3(gateway.x, 0, gateway.z));
    const auto capacity = rings.patches().size();
    float maximum = 0;
    unsigned changes = 0, peak = 0;
    std::vector<world::Patch> shown(rings.patches().begin(),rings.patches().end());
    world::Publication publication;
    publication.reset(capacity);
    disjoint(shown);
    for (int i = 0; i <= frames*2; ++i) {
        const float distance = float(i <= frames ? i : frames * 2 - i) * speed / hz;
        const auto position = direction * distance + glm::vec3(0, altitude, 0);
        const auto point = world::projected(position, world::fort());
        advanceStream(stream,point);
        const bool moving=rings.advance(point,altitude);
        if (moving) ++changes;
        const auto next=rings.patches();
        disjoint(next,shown);
        unsigned uploads=0, required=0;
        for (const auto slot : publication.updates(shown,next,moving,point)) {
            if (next[slot].step) {
                ++uploads;
                if (shown[slot]!=next[slot]) ++required;
            }
            shown[slot]=next[slot];
        }
        require(std::ranges::equal(next,shown), "Quadtree transition split across frames");
        require(uploads<=std::max(required,unsigned(tile_lod::uploads_per_frame)), "Unbudgeted background refresh");
        peak=std::max(peak,uploads);
        coverage(rings, point);
        require(rings.patches().size() == capacity, "Pool resized during flight");
        const float height = world::height(position.x, position.z);
        require(std::isfinite(height) && height >= 0 && height < altitude, "Invalid terrain under the aircraft");
        if (i % 1200 == 0 && !world::obstacle(position, {position.x, 0, position.z})) {
            const auto hit = world::raycast(position, {0,-1,0}, altitude + 1);
            require(hit && std::abs(hit->position.y - height) < .01f && hit->normal.y > 0,
                    "Vertical ray missed terrain or crossed the water plane");
        }
        maximum = std::max(maximum, height);
    }
    require(maximum > runway::center.y && changes > 0, "Detail transition missing");
    require(cache.tileRevision > cache.resident, "Flight did not replace a resident grid");
    require(cache.misses == 0 && cache.resident > 1 &&
            cache.resident <= unsigned(tile_lod::resident_regions + tile_lod::resident_theaters) + 1,
            "Streaming failure or cache over budget");
    std::cout << frames*2 << " ticks at 300 m/s, " << changes << " transitions, " << capacity
              << " slots, peak " << peak << " uploads, tallest ground " << maximum << " m, "
              << cache.tileRevision-1 << " arrivals, " << cache.misses << " misses\n";
}
