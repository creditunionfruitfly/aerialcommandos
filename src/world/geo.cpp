#include "geo.hpp"
#include "airfield.hpp"
#include "chart_palette.hpp"
#include "chart_settings.hpp"
#include "runway.hpp"
#include "terrain.hpp"
#include "tampa.hpp"
#include "skyway.hpp"
#include "ground_palette.hpp"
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
    if (std::abs(east - runway::center.x) <= 2 * airfield::island_east_m &&
        std::abs(south - runway::center.z) <= 2 * airfield::island_south_m) {
        const float r = loofah::radius(east, south);
        if (r <= airfield::water) return loofah::elevation(r);
    }
    return std::max(0.f, atlas().floor(projected({east, 0, south}, fort())));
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

bool obstacles(vec3 start, vec3 end, float radius) {
    namespace a = airfield;
    namespace s = structures;
    const auto solid = [&](vec3 foot, vec3 size) {
        const vec3 width{size.x * .5f, 0, size.z * .5f};
        const vec3 base = foot + vec3(0, runway::center.y - a::apron_drop_m, 0);
        return segmentBox(start, end, base - width - radius, base + width + vec3(0, size.y, 0) + radius);
    };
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
    return sweepGround(start, direction / length, range, 0);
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
