#include "terrain.hpp"
#include "airfield.hpp"
#include "ground_palette.hpp"
#include "tile_encoding.hpp"
#include "tile_lod.hpp"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <stdexcept>

namespace world {
namespace {
namespace ink = ground_palette;
namespace code = tile_encoding;
using storage::Ring, storage::Tile, storage::Spec;
using glm::vec3;

constexpr unsigned west = 1, east = 2, north = 4, south = 8;
constexpr unsigned nw = 16, ne = 32, sw = 64, se = 128;

// Eight neighboring slots matter. Missing diagonal data must also feather
// to the parent at a three-tile junction.
unsigned adjacent(const Spec& a, const Spec& b) {
    if (a.ring != b.ring) return 0;
    if (b.east() == a.west) {
        if (a.north == b.north) return west;
        if (a.north == b.south()) return nw;
        if (a.south() == b.north) return sw;
    }
    if (a.east() == b.west) {
        if (a.north == b.north) return east;
        if (a.north == b.south()) return ne;
        if (a.south() == b.north) return se;
    }
    if (a.west == b.west) {
        if (a.north == b.south()) return north;
        if (a.south() == b.north) return south;
    }
    return 0;
}

float weight(float x, float z, const Spec& spec, unsigned links) {
    if (spec.ring == Ring::base) return 1.f;
    const float radius = spec.ring == Ring::region ? tile_lod::region_blend_m : tile_lod::theater_blend_m;
    const float right = float(spec.east() - spec.west) - x;
    const float bottom = float(spec.north - spec.south()) - z;
    const bool left = x < right, top = z < bottom;
    const float dx = std::min(x, right), dz = std::min(z, bottom);
    float nearest = radius;
    if (!(links & (left ? west : east))) nearest = std::min(nearest, dx);
    if (!(links & (top ? north : south))) nearest = std::min(nearest, dz);
    const unsigned corner = left ? (top ? nw : sw) : (top ? ne : se);
    if (!(links & corner) && dx < nearest && dz < nearest)
        nearest = std::min(nearest, std::sqrt(dx * dx + dz * dz));
    return glm::smoothstep(0.f, radius, nearest);
}

vec3 cover(std::uint8_t kind, float depth) {
    // USGS Annual NLCD class numbers. Keep the crop and forest signatures
    // inside the grass layer so fields remain readable from flight altitude.
    switch (kind) {
        case 21: return ink::park;
        case 22: return ink::suburb;
        case 23: return ink::built;
        case 24: return ink::dense;
        case 31: return ink::sand;
        case 41: case 42: case 43: return ink::forest;
        case 52: return ink::scrub;
        case 71: return ink::grass;
        case 81: return ink::pasture;
        case 82: return ink::fields;
        case 90: return ink::wetland;
        case 95: return ink::marsh;
        case 11: case 250:
            return glm::mix(kind == 11 ? ink::silt : ink::shelf, ink::channel,
                            glm::smoothstep(0.f, ink::deep_m, depth));
        default: return ink::channel;
    }
}

template<bool color>
Ground lookup(const Tile& tile, float x, float z) {
    const auto& spec = *tile.spec;
    const float col = x / float(spec.spacing), row = z / float(spec.spacing);
    const auto left = std::min(int(col), spec.cols - 2), top = std::min(int(row), spec.rows - 2);
    const auto i = std::size_t(top) * std::size_t(spec.cols) + std::size_t(left);
    const auto j = i + std::size_t(spec.cols);
    const float u = col - float(left), v = row - float(top);
    const auto fetch = [&](std::size_t at) {
        auto value = tile.grid[at];
        Ground point{float(value.height) / code::height_scale, 0, {}};
        if constexpr (color) {
            point.shore = (float(value.coast) - code::coast_bias) * float(spec.spacing) / code::coast_scale;
            point.tint = cover(value.land, -point.elevation);
            if (!tile.photo.empty()) {
                const unsigned sample = tile.photo[at];
                if (sample) {
                    const auto rgb = vec3(float(sample >> 11), float((sample >> 5) & 63), float(sample & 31)) /
                                     vec3(31, 63, 31);
                    point.tint = glm::mix(point.tint, rgb * rgb * ink::color_gain, ink::color_mix);
                }
            }
        }
        return point;
    };
    const auto blend = [](const Ground& a, const Ground& b, float w) {
        Ground mixed{std::lerp(a.elevation, b.elevation, w), 0, {}};
        if constexpr (color) {
            mixed.shore = std::lerp(a.shore, b.shore, w);
            mixed.tint = glm::mix(a.tint, b.tint, w);
        }
        return mixed;
    };
    return blend(blend(fetch(i), fetch(i+1), u), blend(fetch(j), fetch(j+1), u), v);
}
} // namespace

void Atlas::link() {
    for (auto& slot : entries_) {
        slot.neighbors = 0;
        for (const auto& next : entries_)
            slot.neighbors |= adjacent(*slot.tile.spec, *next.tile.spec);
    }
    ++revision_;
}

bool Atlas::contains(const Spec& spec) const {
    return std::ranges::any_of(entries_, [&](const auto& item) { return item.tile.spec == &spec; });
}

void Atlas::insert(Tile&& tile) {
    if (!tile.spec || tile.grid.size() != std::size_t(tile.spec->cols) * std::size_t(tile.spec->rows) ||
        tile.photo.size() != (tile.spec->photo() ? tile.grid.size() : 0))
        throw std::invalid_argument("Invalid terrain tile");
    const auto& spec = *tile.spec;
    if (contains(spec)) return;
    entries_.push_back({std::move(tile), 0});
    std::ranges::sort(entries_, {}, [](const auto& item) { return item.tile.spec->ring; });
    link();
}

void Atlas::evict(const Spec& spec) {
    if (spec.ring == Ring::base) return;
    if (std::erase_if(entries_, [&](const auto& item) { return item.tile.spec == &spec; })) link();
}

void Atlas::clear() {
    entries_.clear();
    ++revision_;
}

template<bool tint>
Ground Atlas::query(Projected position) const {
    Ground result{-ink::deep_m, ink::deep_m, ink::channel};
    const Spec* previous = nullptr;
    for (const auto& entry : entries_) {
        const auto& spec = *entry.tile.spec;
        if (previous && previous->ring == spec.ring) continue;
        if (!(position.east >= spec.west && position.east <= spec.east() &&
              position.north >= spec.south() && position.north <= spec.north)) continue;
        const float x = float(position.east - spec.west), z = float(spec.north - position.north);
        const float w = weight(x, z, spec, entry.neighbors);
        if (w == 0.f) continue;
        previous = &spec;
        const auto next = lookup<tint>(entry.tile, x, z);
        result.elevation = std::lerp(result.elevation, next.elevation, w);
        if constexpr (tint) {
            result.shore = std::lerp(result.shore, next.shore, w);
            result.tint = glm::mix(result.tint, next.tint, w);
        }
    }
    // Fort Loofah is fictional. Feather the shell beach into the measured
    // lake bed rather than letting the water drop straight to full depth.
    const auto home = fort();
    const auto eastM = float(position.east - home.east);
    if (std::abs(eastM) < airfield::island_east_m * 2) {
        const auto southM = float(home.north - position.north);
        if (std::abs(southM) < airfield::island_south_m * 2) {
            const auto radius = loofah::radius(eastM, southM);
            const auto w = glm::smoothstep(airfield::water, airfield::shelf_radius, radius);
            result.elevation = std::lerp(airfield::shelf_top_m, result.elevation, w);
            if constexpr (tint) result.tint = glm::mix(airfield::shelf_hue, result.tint, w);
        }
    }
    return result;
}

Ground Atlas::sample(Projected position) const { return query<true>(position); }
float Atlas::floor(Projected position) const { return query<false>(position).elevation; }

Atlas& atlas() {
    static Atlas terrain;
    return terrain;
}
} // namespace world
