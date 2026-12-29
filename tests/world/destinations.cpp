#include "assets.hpp"
#include "world/stream.hpp"
#include "easy.hpp"
#include "ground_palette.hpp"
#include "play_data.hpp"

#include <chrono>
#include <cmath>
#include <iomanip>
#include <thread>

namespace {
using namespace world;
using storage::Ring, storage::Spec;

// Inspect what the chart selection really loads, including the view from
// the air start south of each pin. Flight timing is tested separately.
const Spec& arrive(Stream& stream, glm::vec3 at) {
    const auto p = projected(at,fort());
    const auto deadline = std::chrono::steady_clock::now()+std::chrono::seconds(30);
    for (int ready = 0; ready < 2;) {
        stream.update(p);
        if (streaming().misses) throw std::runtime_error(streaming().lastMiss);
        if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("Chart tiles did not settle");
        ready = streaming().pending ? 0 : ready+1;
        std::this_thread::yield();
    }
    const Spec* finest = nullptr;
    for (const auto& tile : storage::catalog()) {
        if (p.east < tile.west || p.east > tile.east() || p.north < tile.south() || p.north > tile.north) continue;
        if (!atlas().contains(tile)) throw std::runtime_error("Missing " + tile.filename() + " under chart pin");
        if (!finest || tile.spacing < finest->spacing) finest = &tile;
    }
    if (!finest) throw std::runtime_error("Chart pin is outside Florida");
    return *finest;
}

void inspect(Stream& stream, Place place) {
    const bool fortStart = place.id == "fort-loofah";
    const auto from = fortStart ? glm::vec3(0,easy::start_height_m,0) :
                      place.position+glm::vec3(0,play_data::arrival_height_m,play_data::approach_offset_m);
    const auto& approach = arrive(stream,from);
    const auto& destination = arrive(stream,place.position);
    for (const auto* tile : {&approach,&destination}) {
        if (fortStart && tile->ring == Ring::base)
            throw std::runtime_error("Training island lacks a regional grid");
        if (place.theater == "tampa-bay" && tile->ring != Ring::theater)
            throw std::runtime_error("Tampa flight leaves the photographed theater");
    }
    const auto above = glm::vec3(place.position.x,from.y,place.position.z);
    if (height(from.x,from.z) >= from.y || blocked(from,above,ground_palette::flight_radius_m))
        throw std::runtime_error("Obstructed chart arrival at " + std::string(place.name));
    const auto hit = raycast(above,{0,-1,0},above.y+1);
    const auto floor = atlas().floor(projected(above,fort()));
    if (!hit || !std::isfinite(hit->position.y) || hit->position.y < -.01f || !std::isfinite(floor))
        throw std::runtime_error("Missing surface at " + std::string(place.name));
    std::cout << std::fixed << std::setprecision(1) << place.id << " approach " << approach.id
              << " pin " << destination.id << " spacing " << destination.spacing
              << " m, bed " << floor << " m, first contact " << hit->position.y << " m\n";
}
} // namespace

int main() {
    if (!world::test::available()) return 0;
    world::Stream stream;
    stream.load(world::test::directory());
    for (std::size_t i = 0; i < world::places().size(); ++i) inspect(stream,world::places()[i]);
}
