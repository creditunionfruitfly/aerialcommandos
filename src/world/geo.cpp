#include "geo.hpp"
#include "airfield.hpp"
#include "chart_palette.hpp"
#include "chart_settings.hpp"
#include "runway.hpp"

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
    static const auto destinations = [] {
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
               + rim_deviation.z * std::sin(rim_harmonics.z * radians);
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

bool onRunway(float east, float south) {
    return 2.f * std::abs(east - runway::center.x) <= runway::width_m &&
           2.f * std::abs(south - runway::center.z) <= runway::length_m;
}

float height(float east, float south) {
    if (onRunway(east, south)) return runway::center.y;
    if (std::abs(east - runway::center.x) > 2 * airfield::island_east_m ||
        std::abs(south - runway::center.z) > 2 * airfield::island_south_m) return 0.f;
    return loofah::elevation(loofah::radius(east, south));
}
} // namespace world
