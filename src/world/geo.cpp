#include "geo.hpp"
#include "airfield.hpp"
#include "chart_palette.hpp"
#include "chart_settings.hpp"
#include "regions.hpp"
#include "cladding.hpp"
#include "runway.hpp"
#include "terrain.hpp"
#include "boardwalk.hpp"
#include "bayside.hpp"
#include "shoretrees.hpp"
#include "skyline.hpp"
#include "spring.hpp"
#include "bridge_details.hpp"
#include "skyway.hpp"
#include "ground_palette.hpp"
#include "grove.hpp"
#include "park.hpp"
#include "structures.hpp"
#include "loofah_cover.hpp"
#include "loofah_service.hpp"
#include "tile_lod.hpp"
#include <glm/geometric.hpp>
#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <stdexcept>

namespace world {
namespace data {
#include "locations.inc"
constexpr std::uint16_t coast[] = {
#include "chart.inc"
};
} // namespace data

std::span<const Anchor> theaters() { return data::theaters; }
std::span<const Anchor> points() { return data::pois; }

Projected fort() {
    static_assert(data::theaters[0].id == "fort-loofah");
    return data::theaters[0].point;
}

Geographic geographic(Projected point) {
    const auto unit = glm::dvec2(point.east,point.north) / double(chart_settings::extent_m);
    const auto northWest = sea::region::geoNorthWest(glm::clamp(unit,0.0,1.0)*2.0 - 1.0);
    return {northWest.x,-northWest.y};
}

glm::dvec3 local(Projected point, Projected origin, double altitude) {
    return {point.east - origin.east, altitude, origin.north - point.north};
}

Projected projected(glm::dvec3 position, Projected origin) {
    return {origin.east + position.x, origin.north - position.z};
}

std::span<const Place> places() {
    static auto destinations = [] {
        std::array<Place, std::size(data::pois) + 1> entries{};
        const auto add = [&](const Anchor& item, std::size_t index) {
            auto location = glm::vec3(local(item.point, fort()));
            location.y = height(location.x, location.z);
            entries[index] = {item.id, item.name, location, item.theater};
        };
        add(theaters().front(), 0);
        std::size_t index = 1;
        for (const auto& item : points()) add(item, index++);
        return entries;
    }();
    static std::uint32_t revision = atlas().revision();
    if (revision != atlas().revision()) {
        for (auto& place : destinations) place.position.y = height(place.position.x, place.position.z);
        revision = atlas().revision();
    }
    return destinations;
}

glm::vec2 mapUV(glm::vec3 position) {
    const auto coordinates = projected(position, fort());
    return {float(coordinates.east / chart_settings::extent_m), float(1.0 - coordinates.north / chart_settings::extent_m)};
}

glm::vec3 fromMap(glm::vec2 uv) {
    const auto side = double(chart_settings::extent_m);
    auto result = glm::vec3(local({uv.x * side, (1.0 - uv.y) * side}, fort()));
    result.y = height(result.x, result.z);
    return result;
}

std::vector<std::uint8_t> chart() {
    using namespace chart_palette;
    constexpr std::array palette{deep, blue, cove, shelf, tide, coast, plain, scrub,
                                 palm, upland, ridge, crest, marsh, street, city, contour};
    constexpr auto edge = std::size_t(chart_settings::pixels);
    std::vector<std::uint8_t> image;
    image.reserve(edge * edge * 4);
    for (const auto word : data::coast) {
        const auto rgb = palette[word >> 12];
        const auto length = std::size_t(word & 0x0fff);
        if (length == 0 || image.size() + length * 4 > edge * edge * 4)
            throw std::runtime_error("Invalid chart run");
        for (std::size_t i = 0; i < length; ++i) {
            image.push_back(std::uint8_t(rgb.r));
            image.push_back(std::uint8_t(rgb.g));
            image.push_back(std::uint8_t(rgb.b));
            image.push_back(255);
        }
    }
    if (image.size() != edge * edge * 4) throw std::runtime_error("Incomplete Florida chart");
    return image;
}

namespace loofah {
namespace {
float shoreScale(float radians) {
    using namespace airfield;
    return 1.f + rim_deviation.x * std::sin(rim_harmonics.x * radians)
               + rim_deviation.y * std::cos(rim_harmonics.y * radians)
               + rim_deviation.z * std::sin(rim_harmonics.z * radians)
               + loofah_cover::amplitude.x * std::cos(loofah_cover::ripples.x * radians)
               + loofah_cover::amplitude.y * std::sin(loofah_cover::ripples.y * radians)
               + loofah_cover::amplitude.z * std::cos(loofah_cover::ripples.z * radians);
}
} // namespace

glm::vec2 shore(float radians) {
    return glm::vec2(airfield::island_east_m * std::cos(radians),
                     airfield::island_south_m * std::sin(radians)) * shoreScale(radians);
}

float radius(float east, float south) {
    const float x = (east - runway::center.x) / airfield::island_east_m;
    const float z = (south - runway::center.z) / airfield::island_south_m;
    return std::sqrt(x * x + z * z) / shoreScale(std::atan2(z, x));
}

float elevation(float r) {
    using namespace airfield;
    const float grassHeight = runway::center.y - apron_drop_m;
    if (r <= plateau) return grassHeight;
    if (r < sand) return std::lerp(grassHeight, beach_m, (r - plateau) / (sand - plateau));
    return std::lerp(beach_m, 0.f, std::min(1.f, (r - sand) / (water - sand)));
}
} // namespace loofah

bool protectedFlight(float east, float south) {
    const auto center = tampa::bridge();
    const auto d = glm::vec2(east - center.x, south - center.z);
    return glm::dot(d, d) <= skyway::quiet_radius_m * skyway::quiet_radius_m;
}

bool onRunway(float east, float south) {
    return 2.f * std::abs(east - runway::center.x) <= runway::width_m &&
           2.f * std::abs(south - runway::center.z) <= runway::length_m;
}

float height(float east, float south) {
    if (onRunway(east, south)) return runway::center.y;
    const auto lake = glm::vec2(east,south)-eola::pin;
    if (eola::within(lake) && eola::offset(lake) <= 0) return eola_site::level_m;
    if (std::abs(east - runway::center.x) <= 2 * airfield::island_east_m &&
        std::abs(south - runway::center.z) <= 2 * airfield::island_south_m) {
        const float r = loofah::radius(east, south);
        if (r <= airfield::water) return loofah::elevation(r);
        const auto deck = spring::height(glm::vec2(east,south) - detail::xz(coasts::spring));
        if (deck > 0) return deck;
    }
    const auto ground = atlas().floor(projected({east, 0, south}, fort()));
    const auto coast = tampa::approach::grade({east,south},ground,false);
    return std::max(0.f, tampa::river::grade({east,south},coast,false));
}

glm::vec3 normal(float east, float south) {
    const float d = std::abs(east) < 2 * airfield::island_east_m && std::abs(south) < 2 * airfield::island_south_m
                    ? ground_palette::near_normal_m : tile_lod::normal_step_m;
    return glm::normalize(glm::vec3(height(east-d, south) - height(east+d, south), 2*d,
                                    height(east, south-d) - height(east, south+d)));
}

namespace {
using glm::vec3;

std::optional<Hit> sweepGround(vec3 start, vec3 direction, float range, float radius) {
    if (std::min(start.y, start.y + range * direction.y) - radius > ground_palette::safe_height_m)
        return std::nullopt;
    const auto clearance = [&](float d) {
        const auto p = start + direction * d;
        return p.y - radius - height(p.x, p.z);
    };
    float previous = 0;
    // Advance to the first sampled crossing, then refine in distance space.
    // The last step always tests the endpoint, even for very short segments.
    for (float d = 0;; d = std::min(range, d + tile_lod::ray_step_m)) {
        if (clearance(d) <= 0) {
            float high = d;
            for (int i = 0; i < int(tile_lod::ray_refine_steps); ++i) {
                const float middle = .5f * (previous + high);
                if (clearance(middle) <= 0) high = middle;
                else previous = middle;
            }
            const auto hit = start + direction * high;
            return Hit{high, hit, normal(hit.x, hit.z)};
        }
        if (d >= range || d + tile_lod::ray_step_m <= d) break;
        previous = d;
    }
    return std::nullopt;
}

bool segmentBox(vec3 start, vec3 end, vec3 low, vec3 high) {
    float a = 0, b = 1;
    for (int i = 0; i < 3; ++i) {
        const float delta = end[i] - start[i];
        if (delta == 0) {
            if (start[i] < low[i] || start[i] > high[i]) return false;
            continue;
        }
        const float nearT = (low[i] - start[i]) / delta;
        const float farT = (high[i] - start[i]) / delta;
        a = std::max(a, std::min(nearT, farT));
        b = std::min(b, std::max(nearT, farT));
        if (a > b) return false;
    }
    return true;
}

// Each span is a swept local rectangle. There is open space below a deck
// and between stays. All shapes are permanent, independent of the render LOD.
struct Solid {
    vec3 p, half;
    std::array<vec3, 3> axes;

    static Solid beam(vec3 a, vec3 b, float width, float depth) {
        const auto z = glm::normalize(b - a);
        const auto x = glm::normalize(vec3(z.z, 0, -z.x));
        const auto y = glm::cross(z, x);
        return {(a+b)*.5f, vec3(width, depth, glm::distance(a, b))*.5f, {x, y, z}};
    }

    std::optional<Hit> intersect(vec3 start, vec3 direction, float range, float radius) const {
        float enter = 0, leave = range;
        vec3 face(0, 1, 0);
        for (int i = 0; i < 3; ++i) {
            const auto axis = axes[std::size_t(i)];
            const auto offset = glm::dot(axis, start - p);
            const auto speed = glm::dot(axis, direction);
            const float clearance = half[i] + radius;
            if (speed == 0) {
                if (std::abs(offset) > clearance) return std::nullopt;
                continue;
            }
            const float a = (-clearance - offset) / speed, b = (clearance - offset) / speed;
            if (std::min(a, b) > enter) {
                enter = std::min(a, b);
                face = speed > 0 ? -axis : axis;
            }
            leave = std::min(leave, std::max(a, b));
            if (enter > leave) return std::nullopt;
        }
        return Hit{enter, start + enter * direction, face};
    }
};

const std::vector<Solid>& bridgeParts() {
    namespace b = bridge_layout;
    namespace d = bridge_details;
    static const auto parts = [] {
        std::vector<Solid> shapes;
        const auto& road = tampa::stations();
        for (std::size_t i = 1; i < road.size(); ++i) {
            const auto& a = road[i-1];
            const auto& z = road[i];
            const float depth = tampa::deckDepth((a.s+z.s)*.5f);
            const float offset = (b::rail_m - depth) * .5f;
            shapes.push_back(Solid::beam(a.point(0, offset), z.point(0, offset), b::width_m, b::rail_m + depth));
        }
        for (const auto& path : tampa::boardwalks()) {
            namespace f = fishing;
            for (std::size_t i = 0; i < path.size(); ++i) {
                const auto& stop = path[i];
                const auto& frame = stop.frame;
                const auto support = [&](float offset, float width, float low, float high) {
                    shapes.push_back({frame.site(offset, (low+high)*.5f),
                                      vec3(width, high-low, f::crosshead_m)*.5f,
                                      {frame.right, vec3(0,1,0), frame.along}});
                };
                const float top = frame.at.y - f::slab_m;
                const float sill = top - f::crosshead_height_m;
                support(0, stop.width, sill, top);
                for (const float side : {-1.f, 1.f}) support(stop.pile(side), f::pile_m, 0, sill);
                if (!i) continue;
                const auto& prev = path[i-1];
                const float offset = .5f * (f::rail_m - f::slab_m);
                shapes.push_back(Solid::beam(prev.frame.point(0, offset), frame.point(0, offset),
                                             std::max(prev.width, stop.width), f::rail_m + f::slab_m));
            }
        }
        tampa::piers([&](const tampa::Section& f, bool main, bool split) {
            const auto column = [&](float x, float w, float length, float floor, float high) {
                shapes.push_back({f.site(x, (floor+high)*.5f), vec3(w, high-floor, length)*.5f,
                                  {f.right, vec3(0,1,0), f.along}});
            };
            if (main) {
                column(0, b::mast_foot_m, b::mast_length_m, f.at.y, bridge_facts::height_m);
                column(0, b::slab_width_m, b::slab_depth_m, 0, f.at.y);
                column(0, d::foundation_radius_m * 2, d::foundation_radius_m * 2, 0, d::jetty_height_m);
            } else if (split) {
                for (float x : {-d::lower_offset_m, d::lower_offset_m})
                    column(x, d::lower_span_m, d::pier_length_m, 0, f.at.y);
            } else column(0, d::pier_width_m, d::pier_length_m, 0, f.at.y);
        });
        tampa::stays([&](vec3 a, vec3 z) {
            shapes.push_back(Solid::beam(a, z, b::stay_radius_m * 2, b::stay_radius_m * 2));
        });
        return shapes;
    }();
    return parts;
}

const std::vector<Solid>& riverParts() {
    namespace h = tampa::river;
    namespace r = riverfront;
    static const auto parts=[] {
        std::vector<Solid> result;
        const auto block=[&](const h::Frame& frame, float side, float low, float high, float width, float depth) {
            result.push_back({frame.at(side,(low+high)*.5f),vec3(width,high-low,depth)*.5f,
                              {frame.across, h::up, frame.along}});
        };
        for (const auto& road : urban::crossings) {
            const h::Span span(road);
            span.pieces([&](const h::Frame& a,const h::Frame& b,float x) {
                // A conservative envelope includes the two hanging girders.
                const auto depth=r::deck_m+r::steel_m;
                const auto rise=.5f*(r::barrier_m-depth);
                result.push_back(Solid::beam(a.at(x,rise),b.at(x,rise),span.width,r::barrier_m+depth));
            });
            for (unsigned i=1;i<span.bays;++i) {
                const auto p=span.support(i);
                for (int j=0; j<road.decks; ++j) {
                    const float x=span.lane(j);
                    const float sill=-r::deck_m-r::cap_m;
                    block(p,x,-p.center.y,sill,r::column_m,r::pillar_m);
                    block(p,x,sill,-r::deck_m,span.width,r::crosshead_m);
                }
            }
            if (road.house) {
                const auto hut=span.house();
                block(hut,0,-hut.center.y,r::hut_m.y+r::roof_m,r::hut_m.x,r::hut_m.z);
            }
        }
        for (const auto& segment : h::walks()) {
            const float height=segment.covered ? r::height_m+r::arch_m : r::rim_m;
            const float center=(height-r::walk_m)*.5f;
            result.push_back(Solid::beam(segment.start.at(segment.center(),center),
                                         segment.end.at(segment.center(),center),
                                         segment.width,r::walk_m+height));
        }
        return result;
    }();
    return parts;
}

const std::vector<Solid>& landingParts() {
    static const auto parts = [] {
        std::vector<Solid> shapes;
        eola::landing([&](vec3 a, vec3 b, float width) {
            const auto cover = vec3(0,eola_site::post_height_m*.5f,0);
            a.y=b.y=0;
            shapes.push_back(Solid::beam(a+cover,b+cover,width,eola_site::post_height_m));
        });
        return shapes;
    }();
    return parts;
}

// The springs have solid shelter, roof and deck rails. Keep the opening
// above the pool clear, including the shallow passage to the boardwalk.
const std::vector<Solid>& bathParts() {
    namespace b = bath;
    static const auto parts = [] {
        std::vector<Solid> shapes;
        const vec3 center = b::gallery + vec3(0,b::span_m.y*.5f,0);
        const vec3 x(b::span_m.x*.5f,0,0);
        shapes.push_back(Solid::beam(center-x,center+x,b::span_m.z,b::span_m.y));
        for (float side : {-1.f,1.f})
            shapes.push_back(Solid::beam(spring::peak,spring::eave(side),spring::roofWidth,b::roof_m));
        const auto mid = [](float east) {
            const auto at = spring::board(east);
            return vec3(at.x,(at.y + b::handrail_m)*.5f,at.z);
        };
        float previous = b::start_m;
        for (const float east : {b::ramp_end_m,b::pier_end_m,b::end_m}) {
            const auto a = mid(previous), c = mid(east);
            shapes.push_back(Solid::beam(a,c,b::width_m,std::max(a.y,c.y)*2));
            previous = east;
        }
        return shapes;
    }();
    return parts;
}

// A bevel, drum or pitched roof needs a convex sweep. Each side is a plane
// clipped in city coordinates so the same geometry survives an origin shift.
struct CityPart {
    struct Face { vec3 outward; float offset; };
    std::vector<Face> faces;
    vec3 low, high;

    explicit CityPart(const urban::Tier& tier) {
        const auto center = tier.building.at({}, tier.high);
        const auto r = glm::length(tier.foot);
        low = {center.x - r, tier.low, center.z - r};
        high = {center.x + r, tier.high, center.z + r};
        faces.reserve(std::size_t(tier.sides())+2);
        faces.push_back({{0, 1, 0}, tier.high});
        faces.push_back({{0,-1, 0}, -tier.low});
        for (int i = 0; i < tier.sides(); ++i) {
            const auto p = tier.corner(i, false);
            const auto n = glm::normalize(glm::cross(tier.corner(i, true)-p, tier.corner(i+1, false)-p));
            faces.push_back({n, glm::dot(n, p)});
        }
    }

    std::optional<Hit> intersect(vec3 start, vec3 direction, float range, float radius) const {
        if (!segmentBox(start, start + direction*range, low-radius, high+radius)) return std::nullopt;
        float enter = 0, leave = range;
        vec3 normal(0,1,0);
        for (const auto& face : faces) {
            const float outside = glm::dot(face.outward, start) - face.offset - radius;
            const float speed = glm::dot(face.outward, direction);
            if (outside > 0) {
                if (speed >= 0) return std::nullopt;
                const float t = -outside / speed;
                if (t > enter) {
                    enter = t;
                    normal = face.outward;
                }
            } else if (speed > 0) leave = std::min(leave, -outside/speed);
            if (enter > leave) return std::nullopt;
        }
        return Hit{enter, start + direction*enter, normal};
    }
};

template<auto Sites>
const std::vector<CityPart>& cityParts() {
    static const auto parts = [] {
        std::vector<CityPart> result;
        for (const auto& building : Sites()) {
            urban::tiers(building, [&](const auto& tier) { result.emplace_back(tier); });
        }
        return result;
    }();
    return parts;
}

std::optional<Hit> scenery(vec3 start, vec3 direction, float range, float radius) {
    if (std::min(start.y, start.y + range * direction.y) - radius > ground_palette::safe_height_m)
        return std::nullopt;
    std::optional<Hit> closest;
    const auto trace = [&](vec3 origin, float reserve, auto parts) {
        const auto p = start - origin;
        const auto box = vec3(reserve + radius);
        if (!segmentBox(p, p + direction*range, -box, box)) return;
        for (const auto& solid : parts()) {
            if (auto hit = solid.intersect(p, direction, range, radius)) {
                hit->position += origin;
                range = hit->distance;
                closest = hit;
            }
        }
    };
    trace(tampa::bridge(), bridge_layout::reserve_m, bridgeParts);
    trace(tampa::city(), district::reserve_m, cityParts<urban::downtown>);
    trace(tampa::city(), river_grid::reserve_m, riverParts);
    trace(eola::reference,central::reserve_m,cityParts<urban::lakefront>);
    trace(coasts::spring, bath::end_m+bath::width_m, bathParts);
    trace(eola::center,eola_site::extent_m,landingParts);
    const auto riverStart=start-tampa::city();
    const vec3 cityBox(river_grid::reserve_m+radius);
    if (segmentBox(riverStart,riverStart+direction*range,-cityBox,cityBox)) {
        static const woodland::Grid promenade(tampa::river::gardens());
        if (auto hit = promenade.trace(riverStart,direction,range,radius)) {
            hit->position += tampa::city();
            range = hit->distance;
            closest = hit;
        }
    }
    const auto groveStart = start-tampa::groveCenter();
    const vec3 shoreBox(bay_grove::reserve_m+radius);
    if (segmentBox(groveStart,groveStart+direction*range,-shoreBox,shoreBox)) {
        static const woodland::Grid grove(tampa::shadeTrees());
        if (auto hit = grove.trace(groveStart,direction,range,radius)) {
            hit->position += tampa::groveCenter();
            range = hit->distance;
            closest = hit;
        }
    }
    const vec3 box(central::reserve_m+radius);
    const auto districtStart = start-eola::center;
    if (segmentBox(districtStart,districtStart+direction*range,-box,box)) {
        // Queries made before the base loads see only the authored park.
        // Keep those from fixing a reduced collision set for a later flight.
        const auto& parkGrid=[]() -> const woodland::Grid& {
            if (atlas().size()) {
                static const woodland::Grid full(eola::trees());
                return full;
            }
            static const woodland::Grid park(eola::trees());
            return park;
        }();
        if (auto hit = parkGrid.trace(districtStart,direction,range,radius)) {
            hit->position += eola::center;
            range = hit->distance;
            closest = hit;
        }
    }
    const auto half = canopy::occlusion_extent_m + vec3(radius,ground_palette::safe_height_m+radius,radius);
    if (segmentBox(start, start + direction*range, -half, half)) {
        static const woodland::Grid grid(woodland::forest());
        if (auto hit = grid.trace(start,direction,range,radius)) closest = hit;
    }
    return closest;
}

bool obstacles(vec3 start, vec3 end, float radius) {
    const auto direction = end - start;
    const auto range = glm::length(direction);
    if (!std::isfinite(range)) return true;
    if (scenery(start, range > 0 ? direction / range : vec3(0), range, radius)) return true;
    namespace a = airfield;
    namespace s = structures;
    const auto solid = [&](vec3 foot, vec3 size) {
        const vec3 width{size.x * .5f, 0, size.z * .5f};
        const vec3 base = foot + vec3(0, runway::center.y - a::apron_drop_m, 0);
        return segmentBox(start, end, base - width - radius, base + width + vec3(0, size.y, 0) + radius);
    };
    const auto dish = cladding::dish_radius_m;
    if (solid(cladding::dish, {dish*2, cladding::dish_height_m+dish, dish*2})) return true;
    const float cap = 2 * s::tower_cap_m;
    const float barrel = 2 * s::tank_radius_m;
    namespace yard = loofah_service;
    if (solid(yard::mast, {yard::mast_radius_m * 2, yard::mast_height_m, yard::mast_radius_m * 2}) ||
        solid(yard::fuel, {yard::fuel_radius_m * 2, yard::fuel_height_m, yard::fuel_spacing_m * yard::fuel_bases}) ||
        solid(yard::supply, yard::supply_size)) return true;
    if (solid(a::tower_base, {cap, a::tower_height_m + s::tower_floor_m + s::tower_antenna_m, cap}) ||
        solid(s::tank_position, {barrel, s::tank_height_m, barrel})) return true;
    for (int i = 0; i < int(a::hangar_count); ++i) {
        const vec3 pos = a::hangar_base + vec3(0, 0, float(i) * a::hangar_pitch_m);
        if (solid(pos, a::hangar_size + vec3(0, s::roof_arc_m, 0))) return true;
    }
    for (int i = 0; i < int(a::barracks_count); ++i) {
        const vec3 pos = a::barracks_base + vec3(0, 0, float(i) * a::barracks_pitch_m);
        if (solid(pos, a::barracks_size + vec3(0, s::barrack_roof_m, 0))) return true;
    }
    return false;
}

bool finite(vec3 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
} // namespace

std::optional<Hit> raycast(vec3 start, vec3 direction, float range) {
    const float length = glm::length(direction);
    if (!finite(start) || !std::isfinite(length) || length <= 0 ||
        !std::isfinite(range) || range < 0) return std::nullopt;
    direction /= length;
    const auto landmark = scenery(start, direction, range, 0);
    const auto limit = landmark ? landmark->distance : range;
#if CAPY_WORLD_PAGES
    // Keep analytic queries near the island, causeways and elevated park lake.
    // Elsewhere the engine walks the exact cells of all resident levels.
    const vec3 half(airfield::island_east_m * 2, ground_palette::safe_height_m, airfield::island_south_m * 2);
    const auto end = start+direction*limit;
    if (atlas().size() && !segmentBox(start,end,-half,half) &&
        !segmentBox(start,end,eola::center-eola_site::extent_m,eola::center+eola_site::extent_m) &&
        !segmentBox(start,end,tampa::bridge()-bridge_layout::reserve_m,tampa::bridge()+bridge_layout::reserve_m) &&
        !segmentBox(start,end,tampa::city()-river_grid::reserve_m,tampa::city()+river_grid::reserve_m) &&
        start.y > height(start.x, start.z)) {
        const auto crosses = direction.y < 0 && -direction.y * limit >= start.y;
        const float dryRange = crosses ? -start.y / direction.y : limit;
        if (const auto terrain = atlas().raycast(start, direction, dryRange)) return terrain;
        if (crosses) return Hit{dryRange, start + dryRange * direction, {0, 1, 0}};
        return landmark;
    }
#endif
    const auto ground = sweepGround(start, direction, limit, 0);
    return ground ? ground : landmark;
}

bool obstacle(vec3 start, vec3 end, float radius) {
    if (!finite(start) || !finite(end) || !std::isfinite(radius) || radius < 0) return true;
    if (std::min(start.y, end.y) - radius > ground_palette::safe_height_m) return false;
    return obstacles(start, end, radius);
}

bool blocked(vec3 start, vec3 end, float radius) {
    if (!finite(start) || !finite(end) || !std::isfinite(radius) || radius < 0) return true;
    if (std::min(start.y, end.y) - radius > ground_palette::safe_height_m) return false;
    if (obstacles(start, end, radius)) return true;
    const auto travel = end - start;
    const float length = glm::length(travel);
    if (!std::isfinite(length)) return true;
    const auto direction = length > 0 ? travel / length : vec3(0);
    return sweepGround(start, direction, length, radius).has_value();
}
} // namespace world
