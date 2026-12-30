#include "assets.hpp"
#include "world/stream.hpp"
#include "world/cover.hpp"
#include "world/park.hpp"
#include "easy.hpp"
#include "ground_palette.hpp"
#include "play_data.hpp"
#include "orlando_grade.hpp"
#include "tile_lod.hpp"
#include "world_review.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <initializer_list>
#include <string_view>
#include <thread>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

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

std::vector<float> streetHeights() {
    namespace district = orlando_grade;
    std::vector<float> samples;
    for (int j=0; j<int(district::side); ++j) {
        for (int i=0; i<int(district::side); ++i) {
            const float x = float(i)*district::step_m, y = float(j)*district::step_m;
            constexpr auto last = (district::side-1)*district::step_m;
            if (std::min({x,y,last-x,last-y}) < district::feather_m) continue;
            samples.push_back(atlas().floor({district::west_m+x,district::north_m-y}));
        }
    }
    // Roads are straight individual strips. Check all four corners of each
    // strip against the permanent area, including the divided avenues.
    for (const auto& road : urban::traces) {
        const auto axis = glm::normalize(road.to()-road.from());
        const auto side = glm::vec2(-axis.y,axis.x)*(road.width*.5f);
        for (auto end : {road.from(),road.to()}) for (auto at : {end-side,end+side}) {
            const auto p = projected(eola::reference+detail::horizontal(at),fort());
            constexpr double last = (district::side-1)*district::step_m;
            const double x = p.east-district::west_m, y = district::north_m-p.north;
            if (std::min({x,y,last-x,last-y}) < district::feather_m)
                throw std::runtime_error("Road crosses the city relief blend");
        }
    }
    const auto street = samples.size();
    for (const auto& tree : eola::trees().trees) {
        const auto p = projected(eola::center+tree.base,fort());
        if (eola::inlandWater(p) && eola::offset({tree.base.x,tree.base.z}) > eola_garden::limit_m)
            throw std::runtime_error("Street tree planted in a lake");
        samples.push_back(atlas().floor(p));
    }
    std::cout << street << " commercial grades and " << samples.size()-street << " tree bases checked\n";
    return samples;
}

void lake(Place place) {
    namespace m = eola_site;
    const auto up = glm::vec3(0,1,0);
    if (glm::distance(place.position,eola::center) > .02f)
        throw std::runtime_error("Lake does not match the chart");
    if (normal(place.position.x,place.position.z) != up)
        throw std::runtime_error("Expected a level water surface");
    const auto bed = atlas().floor(projected(place.position,fort()));
    if (std::abs(m::level_m-bed-m::depth_m) > .01f)
        throw std::runtime_error("Lake basin missing");
    for (int i=0; i<int(m::rim_steps); ++i) {
        const float angle = detail::turn*float(i)/m::rim_steps;
        const auto r = eola::shore(angle);
        if (r+m::overlap_m >= coasts::lake_eola_m)
            throw std::runtime_error("Calm plane does not cover the full lake");
        const auto sample = [&](float d) {
            return place.position + detail::horizontal(detail::circle(angle)*(r+d));
        };
        const auto inner=sample(-m::shoal_m);
        const auto wet = raycast(inner+up*100.f,-up,150);
        if (!wet || std::abs(wet->position.y-m::level_m) > .01f)
            throw std::runtime_error("Water missed during lake crossing");
        const auto bank=sample(m::walk_m);
        if (std::abs(height(bank.x,bank.z)-m::level_m-eola::profile(m::walk_m)) > .01f)
            throw std::runtime_error("Disagreement at raised walk");
        const auto outer=sample(m::end_m);
        if (blocked(inner+up*100.f,outer+up*100.f,ground_palette::flight_radius_m))
            throw std::runtime_error("Obstructed low lake flyby");
    }
    eola::landing([&](auto a,auto b,float) {
        const auto p = place.position+(a+b)*.5f;
        if (!obstacle(p+up*5.f,p-up*2.f))
            throw std::runtime_error("Missing landing at lake");
    });
    if (eola::trees().trees.size()<=std::size_t(boulevards::count))
        throw std::runtime_error("Missing park canopy or street plantings");
    for (const auto& tree : eola::trees().trees) {
        const auto p = place.position+tree.base;
        if (!obstacle(p+up*tree.height,p-up,1))
            throw std::runtime_error("Missing park tree");
    }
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
using test::settle;

const Spec& arrive(Stream& stream, glm::vec3 at) {
    return settle(stream,projected(at,fort()));
}

const Spec& grid(std::string_view id) {
    const auto catalog = storage::catalog();
    const auto entry = std::ranges::find(catalog,id,&Spec::id);
    if (entry == catalog.end()) throw std::runtime_error("Missing survey grid");
    return *entry;
}

glm::vec3 site(std::string_view id) {
    for (const auto& place : places()) if (place.id == id) return place.position;
    throw std::runtime_error("Missing chart destination");
}

// Four surveys meet at the northeast corner of the Skyway grid. Depart
// toward downtown and jump back before the fifth transfer completes.
void returnToJunction(Stream& stream) {
    const auto& bridge = grid("skyway");
    const Projected junction{double(bridge.east()),double(bridge.north)};
    settle(stream,junction);
    const auto& downtown = grid("tampa");
    if (atlas().contains(downtown)) throw std::runtime_error("Expected a replacement request");
    const auto away = projected(site("tampa"),fort());
    const auto& status = streaming();
    const auto deadline = std::chrono::steady_clock::now()+std::chrono::seconds(30);
    const auto step = [&](Projected p) {
        stream.update(p);
        if (status.misses) throw std::runtime_error(status.lastMiss);
        if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("Bay jump timeout");
        std::this_thread::yield();
    };
    while (status.activeTile != downtown.id) step(away);
    const auto revision = status.tileRevision;
    while (status.pending) step(junction);
    if (status.tileRevision != revision || atlas().contains(downtown))
        throw std::runtime_error("Late read replaced a grid under the aircraft");
    for (auto key : {"skyway","lower-bay","gulfport","channel"})
        if (!atlas().contains(grid(key))) throw std::runtime_error("Uncovered junction after a chart jump");
}

void bay(Stream& stream) {
    const auto start = site("sunshine-skyway"), end = site("tampa");
    const std::array<std::string_view,4> expected{"skyway","gulfport","channel","tampa"};
    std::size_t leg = 0;
    const int steps = int(std::ceil(glm::length(end - start) / float(arrive(stream,start).spacing)));
    for (int i = 0; i <= steps; ++i) {
        const auto at = glm::mix(start,end,float(i)/float(steps));
        const auto& tile = arrive(stream,at);
        if (tile.id != expected[leg]) ++leg;
        if (leg >= expected.size() || tile.id != expected[leg] || !tile.photo())
            throw std::runtime_error("Missing aerial grid on the direct Skyway to Tampa flight");
    }
    if (leg + 1 != expected.size()) throw std::runtime_error("Incomplete Bay flight");
    std::cout << steps+1 << " sample positions from Skyway to downtown stayed in the photographed grids\n";
}

// Fly the inland and coastal approaches, including crossings between independent
// source grids. A jump should fetch the flight surface before this returns.
void approach(Stream& stream, glm::vec3 origin, std::initializer_list<glm::vec3> stations,
              bool offshore = false) {
    if (stations.size() < 2) throw std::runtime_error("Empty test approach");
    auto previous = *stations.begin();
    for (auto next = stations.begin()+1; next != stations.end(); ++next) {
        for (int i = 0; i <= int(world_review::sweep_samples); ++i) {
            const auto at = origin+glm::mix(previous,*next,float(i)/world_review::sweep_samples);
            const auto& survey = arrive(stream,at);
            const auto surface = height(at.x,at.z);
            if (survey.ring == Ring::base || !(surface < at.y))
                throw std::runtime_error("Missing or obstructed regional approach");
            if (offshore && surface != 0)
                throw std::runtime_error("Offshore approach crossed dry terrain over " + std::string(survey.id));
            if (atlas().size() > 1 + std::size_t(tile_lod::resident_regions + tile_lod::resident_theaters))
                throw std::runtime_error("Exceeded the streaming budget on approach");
        }
        previous = *next;
    }
}

void routes(Stream& stream) {
    using namespace world_review;
    const auto lakeOrigin = site("orlando-lake-eola");
    approach(stream,lakeOrigin,{chain_start_m,trail_lake_m,trail_reeds_m,chain_fork_m,
                                lake_pools_m,lake_turn_m,city_bank_m,lake_run_m});
    approach(stream,lakeOrigin,{chain_fork_m,marsh_banks_m,marsh_bend_m,city_bank_m,lake_run_m});
    const auto coastOrigin = site("tampa");
    approach(stream,coastOrigin,{gulf_start_m,gulf_shore_m,gulf_sound_m,gulf_wake_m,
                                 gulf_outer_m,gulf_tanker_m,gulf_wide_m,gulf_line_m,gulf_inlet_m},true);
    approach(stream,coastOrigin,{gulf_tanker_m,gulf_tight_m,gulf_line_m},true);
}

void inspect(Stream& stream, Place place, Coverage& coverage) {
    const bool fortStart = place.id == "fort-loofah";
    const auto from = fortStart ? glm::vec3(0,easy::start_height_m,0) :
                      place.position+glm::vec3(0,play_data::arrival_height_m,play_data::approach_offset_m);
    const auto& approach = arrive(stream,from);
    const auto& destination = arrive(stream,place.position);
    if (place.id == "orlando-lake-eola") lake(place);
    for (const auto* tile : {&approach,&destination}) {
        // The distant summit and offshore dive site intentionally fly on
        // statewide data. Every coastal pin and its start need a finer grid.
        if (tile->ring == Ring::base && place.id != "britton-hill" && place.id != "green-banana-hole")
            throw std::runtime_error("No detail at the approach or pin for " + std::string(place.name));
        if ((place.theater == "tampa-bay" || place.theater == "orlando") && !tile->photo())
            throw std::runtime_error("Flight leaves the photographed theater");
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
    const auto permanent = streetHeights();
    // Jump to the Bay while a distant read is still queued. A later visit
    // to Lake Eola must be eligible for a fresh request.
    stream.update(projected(site("orlando-lake-eola"),fort()));
    if (streaming().activeTile != "lake-eola")
        throw std::runtime_error("Expected an Orlando survey request");
    returnToJunction(stream);
    bay(stream);
    if (streaming().misses || atlas().contains(grid("lake-eola")))
        throw std::runtime_error("A late Orlando read displaced the Bay");
    for (std::size_t i = 0; i < world::places().size(); ++i) {
        const auto place = world::places()[i];
        inspect(stream,place,coverage);
        if (place.id == "orlando-lake-eola" && permanent != streetHeights())
            throw std::runtime_error("District moved during Orlando survey admission");
    }
    routes(stream);
    if (!coverage.mixed || glm::any(glm::lessThan(coverage.maximum,glm::vec4(.5f))))
        throw std::runtime_error("Missing surface family or no mixed samples");
    std::cout << "All four terrain families and blended boundaries verified\n";
}
