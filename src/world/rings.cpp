#include "rings.hpp"
#include "chart_settings.hpp"
#include "tile_lod.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace world {
namespace {
namespace lod = tile_lod;
constexpr int cells = int(lod::patch_cells);
constexpr int extent = int(chart_settings::extent_m);
constexpr int farStep = int(lod::far_spacing_m), nearStep = int(lod::near_spacing_m);
constexpr int roots = extent / (cells * farStep);
static_assert(roots * cells * farStep == extent);
static_assert(farStep % nearStep == 0 && std::has_single_bit(unsigned(farStep / nearStep)));

std::array<Patch,4> children(Patch parent) {
    const int step = parent.step / 2, side = step * cells;
    const int x = parent.x, z = parent.z;
    return {Patch{x, z, step}, Patch{x+side, z, step}, Patch{x, z+side, step}, Patch{x+side, z+side, step}};
}

Patch enclosing(Patch child) {
    const int width = child.width() * 2;
    return {child.x / width * width, child.z / width * width, child.step * 2};
}

int distance(Patch p, int x, int z) {
    const auto horizontal = std::max(p.x - x, x - p.x - p.width());
    const auto vertical = std::max(p.z - z, z - p.z - p.width());
    return std::max(0, std::max(horizontal, vertical));
}
} // namespace

int Patch::width() const { return cells * step; }
bool Patch::contains(int east, int south) const {
    return east >= x && east < x + width() && south >= z && south < z + width();
}
Projected Patch::point(int i, int j) const {
    return {double(x + step*i), double(extent - z - step*j)};
}

unsigned Rings::levelCount() const {
    return std::bit_width(unsigned(farStep / nearStep));
}

Rings::Focus Rings::focus(Projected eye, float altitude) {
    const double edge = double(extent);
    const auto bounded = [&](double p) {
        return int(std::clamp(std::isfinite(p) ? p : 0., -edge, 2 * edge));
    };
    // A refinement decision can change only on a patch boundary.
    const auto bucket = [&](double value) {
        const int x = bounded(value);
        const int size = cells * nearStep;
        return x >= 0 ? x / size * size : -((-x + size - 1) / size) * size;
    };
    return {bucket(eye.east), bucket(edge - eye.north), bucket(altitude)};
}

bool Rings::refine(Patch p, Focus at) {
    if (p.step <= nearStep || at.height > p.width() * int(lod::height_factor)) return false;
    // Bias the bucket to its midpoint. At most 3 by 3 parents can be split
    // per level. There is therefore a fixed upper bound on pool occupancy.
    constexpr int offset = cells * nearStep / 2;
    return distance(p, at.x + offset, at.z + offset) < p.width();
}

void Rings::initial(Patch patch, Focus at) {
    if (refine(patch, at)) {
        for (const auto child : children(patch)) initial(child, at);
    } else {
        leaves_.push_back(patch);
    }
}

void Rings::reset(Projected eye, float altitude) {
    const auto at = focus(eye, altitude);
    leaves_.clear();
    const auto capacity = roots*roots + 3*9*(levelCount()-1) + 3;
    leaves_.reserve(capacity);
    constexpr int span = cells * farStep;
    for (int z = 0; z < roots; ++z)
        for (int x = 0; x < roots; ++x)
            initial({x*span, z*span, farStep}, at);
    live_ = leaves_.size();
    if (live_ > capacity) throw std::logic_error("Tile pool capacity");
    leaves_.resize(capacity);
    neighbors();
    previous_ = at;
    settled_ = true;
}

std::size_t Rings::slotAt(int x, int z) const {
    for (std::size_t i = 0; i < leaves_.size(); ++i) {
        if (leaves_[i].contains(x, z)) return i;
    }
    return leaves_.size();
}

void Rings::neighbors() {
    for (auto& p : leaves_) {
        if (!p.step) continue;
        const int centerX = p.x + p.width()/2, centerZ = p.z + p.width()/2;
        const auto sample = [&](int x, int z) {
            const auto other = slotAt(x, z);
            return other == leaves_.size() ? p.step : std::max(p.step, leaves_[other].step);
        };
        p.edges = {sample(p.x-1, centerZ), sample(p.x+p.width(), centerZ),
                   sample(centerX, p.z-1), sample(centerX, p.z+p.width())};
    }
}

bool Rings::advance(Projected eye, float altitude) {
    const auto at = focus(eye, altitude);
    if (settled_ && at.x == previous_.x && at.z == previous_.z && at.height == previous_.height) return false;
    previous_ = at;
    settled_ = false;
    std::size_t split = leaves_.size();
    int bestStep = 0, nearest = std::numeric_limits<int>::max();
    for (std::size_t i = 0; i < leaves_.size(); ++i) {
        const auto& p = leaves_[i];
        if (!p.step || !refine(p, at)) continue;
        const int d = distance(p, at.x, at.z);
        if (p.step > bestStep || (p.step == bestStep && d < nearest)) {
            split = i;
            bestStep = p.step;
            nearest = d;
        }
    }
    if (split != leaves_.size() && live_+3 <= leaves_.size()) {
        const auto group = children(leaves_[split]);
        std::size_t i = 1;
        leaves_[split] = group[0];
        for (auto& slot : leaves_) {
            if (slot.step) continue;
            slot = group[i++];
            if (i == group.size()) break;
        }
        live_ += 3;
        neighbors();
        return true;
    }
    std::array<std::size_t, 4> chosen{};
    Patch merged;
    int farthest = -1;
    for (const auto& p : leaves_) {
        if (!p.step || p.step == farStep) continue;
        const auto parent = enclosing(p);
        if (p.x != parent.x || p.z != parent.z || refine(parent, at)) continue;
        const int d = distance(parent, at.x, at.z);
        if (d <= farthest) continue;
        const auto group = children(parent);
        std::array<std::size_t, 4> slots{};
        bool ready = true;
        for (std::size_t j = 0; j < group.size(); ++j) {
            slots[j] = slotAt(group[j].x, group[j].z);
            if (slots[j] == leaves_.size() || leaves_[slots[j]].step != p.step) {
                ready = false;
                break;
            }
        }
        if (ready) {
            farthest = d;
            merged = parent;
            chosen = slots;
        }
    }
    if (merged.step) {
        for (auto slot : chosen) leaves_[slot] = {};
        leaves_[chosen.front()] = merged;
        live_ -= 3;
        neighbors();
        return true;
    }
    settled_ = true;
    return false;
}
} // namespace world
