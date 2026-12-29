#include "assets.hpp"
#include "world/stream.hpp"
#include "world/cover.hpp"
#include "easy.hpp"
#include "ground_palette.hpp"
#include "play_data.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <thread>

namespace {
using namespace world;
using storage::Ring, storage::Spec;

void materials() {
    // One NLCD sample per family. Resolve all four at one site before
    // comparing with a single pass through an equal blend.
    constexpr std::array<std::uint8_t,4> ids{31,71,95,23};
    Ground point{1,0,glm::vec3(.25f)};
    glm::vec3 tint{};
    glm::vec2 uv{};
    for (int i = 0; i < 4; ++i) {
        point.layers = cover::classify(ids[std::size_t(i)],0).layers;
        if (point.layers[i] != 1) throw std::runtime_error("Incorrect terrain family");
        const auto m = cover::paint(point,197,311);
        tint += m.tint*.25f;
        uv += m.uv*.25f;
    }
    point.layers = glm::vec4(.25f);
    const auto mixed = cover::paint(point,197,311);
    if (glm::length(tint-mixed.tint) > .0001f || glm::length(uv-mixed.uv) > .0001f)
        throw std::runtime_error("Material weights lost during shading");
}

struct Coverage {
    glm::vec4 maximum{};
    bool mixed = false;
    void inspect(Projected center, int step) {
        for (int j = -8; j <= 8; ++j) {
            for (int i = -8; i <= 8; ++i) {
                const auto p = atlas().sample({center.east+i*step,center.north+j*step});
                const float sum = glm::dot(p.layers,glm::vec4(1));
                if (!std::isfinite(sum) || std::abs(sum-1) > .0001f)
                    throw std::runtime_error("Cover weights do not sum to one");
                for (int k = 0; k < 4; ++k) {
                    const float weight = p.layers[k];
                    if (weight < -.0001f || weight > 1.0001f) throw std::runtime_error("Invalid cover weight");
                    if (weight > .01f && weight < .99f) mixed = true;
                }
                maximum = glm::max(maximum,p.layers);
            }
        }
    }
};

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

void inspect(Stream& stream, Place place, Coverage& coverage) {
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
    coverage.inspect(projected(place.position,fort()),destination.spacing);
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
    materials();
    if (!world::test::available()) return 0;
    world::Stream stream;
    stream.load(world::test::directory());
    Coverage coverage;
    for (std::size_t i = 0; i < world::places().size(); ++i) inspect(stream,world::places()[i],coverage);
    if (!coverage.mixed || glm::any(glm::lessThan(coverage.maximum,glm::vec4(.5f))))
        throw std::runtime_error("Missing surface family or no mixed samples");
    std::cout << "All four terrain families and blended boundaries verified\n";
}
