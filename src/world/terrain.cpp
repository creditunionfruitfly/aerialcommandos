#include "terrain.hpp"
#include "harbor.hpp"
#include "airfield.hpp"
#include "cover.hpp"
#include "eola.hpp"
#include "spring.hpp"
#include "ground_palette.hpp"
#include "orlando_grade.hpp"
#include "tile_encoding.hpp"
#include "tile_lod.hpp"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <stdexcept>

namespace world {
tampa::river::Sample tampa::river::cell(unsigned column,unsigned row) {
    static constexpr std::uint32_t field[] = {
#include "river_samples.inc"
    };
    static_assert(std::size(field)*2==side*side);
    const auto index=column+side*row;
    const auto bits=field[index/2] >> ((index&1u) ? 0 : 16);
    return {static_cast<std::uint16_t>(bits&0xffffu)};
}

namespace eola {
namespace grade = orlando_grade;
constexpr unsigned side = unsigned(grade::side);
constexpr unsigned waterBit = 0x8000;

static unsigned cell(unsigned column, unsigned row) {
    static constexpr std::uint32_t field[] = {
#include "orlando_grade.inc"
    };
    static_assert(std::size(field)*2 == side*side);
    const auto index = column+side*row;
    return (field[index/2] >> ((index&1u) ? 0 : 16)) & 0xffffu;
}

bool inlandWater(Projected point) {
    const double x = (point.east-grade::west_m)/grade::step_m;
    const double y = (grade::north_m-point.north)/grade::step_m;
    return x >= 0 && x <= side-1 && y >= 0 && y <= side-1 &&
           (cell(unsigned(x+.5),unsigned(y+.5)) & waterBit) != 0;
}

// A tree planted at startup must still meet the ground when the 16 km tile
// arrives. Use the same surveyed decimetres here, with a narrow outer blend.
static float foundation(Projected point, float fallback) {
    constexpr float last = (side-1)*grade::step_m;
    const float x = float(point.east-grade::west_m);
    if (!(x >= 0 && x <= last)) return fallback;
    const float y = float(grade::north_m-point.north);
    if (!(y >= 0 && y <= last)) return fallback;
    const float u = x/grade::step_m, v = y/grade::step_m;
    const auto col = std::min(unsigned(u),side-2), row = std::min(unsigned(v),side-2);
    const auto sample = [&](unsigned j) {
        const auto a = float(cell(col,j)&(waterBit-1));
        const auto b = float(cell(col+1,j)&(waterBit-1));
        return std::lerp(a,b,u-float(col));
    };
    const float surface = std::lerp(sample(row),sample(row+1),v-float(row))/tile_encoding::height_scale;
    const auto margin = std::min({x,y,last-x,last-y});
    return std::lerp(fallback,surface,glm::smoothstep(0.f,grade::feather_m,margin));
}
} // namespace eola

namespace {
namespace ink = ground_palette;
namespace code = tile_encoding;
using storage::Ring, storage::Tile, storage::Spec;
using glm::vec3;

#if !CAPY_WORLD_PAGES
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

#endif

template<bool color>
Ground lookup(const Tile& tile, std::size_t i, float u, float v) {
    const auto& spec = *tile.spec;
    const auto j = i + std::size_t(spec.cols);
    const auto fetch = [&](std::size_t at) {
        auto value = tile.grid[at];
        Ground point{float(value.height) / code::height_scale, 0, {}};
        if constexpr (color) {
            point.shore = (float(value.coast) - code::coast_bias) * float(spec.spacing) / code::coast_scale;
            const auto material = cover::classify(value.land,-point.elevation);
            point.tint = material.tint;
            point.layers = material.layers;
            point.woody = material.woody;
            if (!tile.photo.empty()) {
                const unsigned sample = tile.photo[at];
                if (sample) {
                    const auto rgb = vec3(float(sample >> 11), float((sample >> 5) & 63), float(sample & 31)) /
                                     vec3(31, 63, 31);
                    // Aerial water has its own photographed reflections.
                    // Retain some bottom variation without doubling that light.
                    const bool submerged = point.elevation < 0;
                    if (submerged) point.tint = cover::classify(250,-point.elevation).tint;
                    point.tint = glm::mix(point.tint, rgb * rgb * ink::color_gain,
                                          submerged ? ink::floor_mix : ink::color_mix);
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
            mixed.layers = glm::mix(a.layers,b.layers,w);
            mixed.woody = std::lerp(a.woody,b.woody,w);
        }
        return mixed;
    };
    return blend(blend(fetch(i), fetch(i+1), u), blend(fetch(j), fetch(j+1), u), v);
}
} // namespace

#if CAPY_WORLD_PAGES
namespace {
namespace lod = tile_lod;
using storage::Progress;
// The catalog is immutable for the session. IDs start at one in Residency.
std::uint64_t id(const Spec& spec) {
    const auto entries = storage::catalog();
    for (std::size_t i = 0; i < entries.size(); ++i)
        if (&entries[i] == &spec) return i + 1;
    throw std::invalid_argument("Unknown terrain catalog entry");
}
} // namespace

std::size_t Atlas::Values::size(const Tile& tile) const {
    if (!tile.spec || tile.photo.size() != (tile.spec->photo() ? tile.grid.size() : 0)) return 0;
    return tile.grid.size();
}

double Atlas::Values::operator()(const Tile& tile, std::size_t i) const {
    return double(tile.grid[i].height) / double(code::height_scale);
}

bool Atlas::Values::equal(const Tile& a, std::size_t i, const Tile& b, std::size_t j) const {
    return a.grid[i] == b.grid[j] && a.photo.empty() == b.photo.empty() &&
           (a.photo.empty() || a.photo[i] == b.photo[j]);
}

Atlas::Atlas()
    : pool_(std::uint32_t(lod::resident_regions + lod::resident_theaters) + 2, 1,
            std::uint64_t(lod::pool_mib) << 20) {}

std::size_t Atlas::size() const { return pool_.ready(); }
bool Atlas::contains(const Spec& spec) const { return pool_.find(id(spec)) != nullptr; }

void Atlas::forget(std::uint64_t key) {
    if (std::erase_if(wanted_, [=](const auto& item) { return item.page.id == key; }))
        pool_.select(wanted_);
}

void Atlas::cancel() {
    if (!ticket_) return;
    const auto ticket = *ticket_;
    if (pool_.current(ticket)) pool_.fail(ticket);
    forget(ticket.id);
    ticket_.reset();
}

bool Atlas::request(const Spec& spec) {
    if (ticket_ || contains(spec) || wanted_.size() == pool_.slots()) return false;
    const auto key = id(spec);
    const double feather = spec.ring == Ring::base ? 0 :
                           spec.ring == Ring::region ? lod::region_blend_m : lod::theater_blend_m;
    const auto bytes = std::uint64_t(spec.cols) * std::uint64_t(spec.rows) *
                       (sizeof(storage::Sample) + (spec.photo() ? sizeof(std::uint16_t) : 0u));
    // The new candidate ranks last. A refused request can never evict the
    // front grid or a previous neighbor before the replacement is ready.
    wanted_.push_back({{key, bytes, double(revision_)},
                       {{double(spec.west), -double(spec.north)}, double(spec.spacing),
                        std::uint32_t(spec.cols), std::uint32_t(spec.rows), feather}});
    pool_.select(wanted_);
    ticket_ = pool_.issue();
    if (ticket_ && ticket_->id == key) return true;
    cancel();
    forget(key);
    return false;
}

Progress Atlas::stage(Tile&& tile) {
    if (!ticket_ || !tile.spec || ticket_->id != id(*tile.spec) || !pool_.stage(*ticket_, std::move(tile))) {
        cancel();
        return Progress::invalid;
    }
    return Progress::more;
}

Progress Atlas::advance() {
    if (!ticket_) return Progress::invalid;
    if (pool_.advance(std::size_t(lod::verify_samples))) {
        ticket_.reset();
        ++revision_;
        return Progress::complete;
    }
    if (pool_.current(*ticket_)) return Progress::more;
    cancel();
    return Progress::invalid;
}

void Atlas::insert(Tile&& tile) {
    if (tile.spec && contains(*tile.spec)) return;
    if (!tile.spec || !request(*tile.spec) || !pool_.complete(*ticket_, std::move(tile))) {
        cancel();
        throw std::invalid_argument("Florida grid admission failed");
    }
    ticket_.reset();
    ++revision_;
}

void Atlas::evict(const Spec& spec) {
    if (spec.ring != Ring::base && contains(spec)) {
        forget(id(spec));
        ++revision_;
    }
}

void Atlas::clear() {
    cancel();
    wanted_.clear();
    pool_.select(wanted_);
    ++revision_;
}

std::optional<Hit> Atlas::raycast(vec3 start, vec3 direction, float range) const {
    const auto origin = fort();
    const glm::dvec3 p{origin.east + start.x, start.y, start.z - origin.north};
    const auto hit = pool_.raycast(p, glm::dvec3(direction), range);
    if (!hit) return std::nullopt;
    const auto d = float(hit->distance);
    return Hit{d, start + d * direction, vec3(hit->normal)};
}
#else
Atlas::Atlas() = default;
std::size_t Atlas::size() const { return entries_.size(); }
bool Atlas::request(const Spec& spec) { return !contains(spec); }
void Atlas::cancel() {}
storage::Progress Atlas::advance() { return storage::Progress::invalid; }
storage::Progress Atlas::stage(Tile&& tile) {
    insert(std::move(tile));
    return storage::Progress::complete;
}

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

#endif

template<bool tint>
Ground Atlas::query(Projected position) const {
    Ground result{-ink::deep_m, ink::deep_m, ink::channel};
    const auto blend = [&](const Ground& next, float w) {
        result.elevation = std::lerp(result.elevation, next.elevation, w);
        if constexpr (tint) {
            result.shore = std::lerp(result.shore, next.shore, w);
            result.tint = glm::mix(result.tint, next.tint, w);
            result.layers = glm::mix(result.layers,next.layers,w);
            result.woody = std::lerp(result.woody,next.woody,w);
        }
    };
#if CAPY_WORLD_PAGES
    const glm::dvec2 p{position.east, -position.north};
    if constexpr (!tint) {
        result.elevation = float(pool_.height(p).value_or(-ink::deep_m));
    } else {
        pool_.sample(p, [&](const auto& level) {
            if (level.weight > 0)
                blend(lookup<tint>(level.tile, level.index(), float(level.uv.x), float(level.uv.y)), float(level.weight));
        });
    }
#else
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
        const float col = x / float(spec.spacing), row = z / float(spec.spacing);
        const auto left = std::min(int(col), spec.cols - 2), top = std::min(int(row), spec.rows - 2);
        const auto i = std::size_t(top) * std::size_t(spec.cols) + std::size_t(left);
        blend(lookup<tint>(entry.tile, i, col - float(left), row - float(top)), w);
    }
#endif
    const auto home = fort();
    const auto eastM = float(position.east - home.east);
    result.elevation = eola::foundation(position,result.elevation);
    if (std::abs(eastM-eola::pin.x) < eola_site::extent_m) {
        const auto at = glm::vec2(eastM,float(home.north-position.north))-eola::pin;
        if (eola::within(at)) {
            namespace site = eola_site;
            const float d = eola::offset(at);
            const float amount = 1.f-glm::smoothstep(site::retain_m,site::blend_m,d);
            const auto layer = cover::classify(d < 0 ? 11 : d < site::reserve_m ? 21 : 23,0);
            blend({site::level_m+eola::profile(d),-d,layer.tint,layer.layers},amount);
        }
    }
    // The fictional island and its shell banks take priority over the lake bed.
    if (std::abs(eastM) < airfield::island_east_m * 2) {
        const auto southM = float(home.north - position.north);
        if (std::abs(southM) < airfield::island_south_m * 2) {
            const auto radius = loofah::radius(eastM, southM);
            if (radius <= airfield::plateau) {
                result.elevation = airfield::shelf_top_m;
            } else {
                const glm::vec2 at{eastM, southM};
                const auto profile = detail::bank::at(at, radius);
                if (profile.distance < profile.span) {
                    const float weeds = detail::bank::field(at / littoral::microbed_m);
                    const float start = std::lerp(-littoral::mud_depth_m, airfield::shelf_top_m, profile.shell);
                    const float weight = glm::smoothstep(0.f, profile.span, profile.distance);
                    const float scallop = weight * (1 - weight) * weeds * littoral::slope_gain;
                    blend({start, profile.distance, detail::bank::bottom(profile, weeds)}, 1 - weight - scallop);
                }
                const auto d = glm::distance(at, detail::xz(coasts::spring));
                if (d < bath::shelf_end_m) {
                    const auto outer = glm::smoothstep(bath::shelf_m, bath::shelf_end_m, d);
                    blend({bath::floor_m, d, ink::silt}, 1 - outer);
                }
            }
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
