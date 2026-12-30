#pragma once
#include "airfield.hpp"
#include "cover.hpp"
#include "rings.hpp"
#include "skyway.hpp"
#include "tampa.hpp"
#include "tile_lod.hpp"
#include <algorithm>
#include <cmath>

namespace world::shoreline {
namespace lod = tile_lod;
namespace code = tile_encoding;

// Keep both the seam and its first differences fixed. Each edge normal
// and tangent depends on the next row in from the edge.
inline bool interior(unsigned i, unsigned j) {
    constexpr auto cells = unsigned(lod::patch_cells);
    return i > 1 && i+1 < cells && j > 1 && j+1 < cells;
}

// This is a sampling choice for one coarse mesh level. The survey, its
// collision field and the finer surfaces keep their original coordinates.
inline const storage::Tile* source(const Patch& patch) {
    if (patch.step != int(lod::shore_step_m)) return nullptr;
    const auto start = patch.point(0,0);
    const auto end = patch.point(int(lod::patch_cells),int(lod::patch_cells));
    const auto intersects = [&](Projected p, double x, double z) {
        return start.east <= p.east+x && end.east >= p.east-x &&
               start.north >= p.north-z && end.north <= p.north+z;
    };
    const auto home = fort();
    if (intersects(home,2*airfield::island_east_m,2*airfield::island_south_m) ||
        intersects(projected(tampa::bridge(),home),skyway::quiet_radius_m,skyway::quiet_radius_m))
        return nullptr;

    // Keep authored districts and all patch crossings between sources
    // unchanged, including the period before a finer grid arrives.
    const storage::Spec* region = nullptr;
    for (const auto& grid : storage::catalog()) {
        if (grid.ring == storage::Ring::theater && start.east <= grid.east() && end.east >= grid.west &&
            start.north >= grid.south() && end.north <= grid.north) return nullptr;
        if (grid.ring == storage::Ring::region && grid.spacing*4 == patch.step &&
            start.east >= grid.west && end.east <= grid.east() &&
            start.north <= grid.north && end.north >= grid.south() &&
            (int(start.east)-grid.west)%grid.spacing == 0 && (grid.north-int(start.north))%grid.spacing == 0)
            region = &grid;
    }
    return region ? atlas().resident(*region) : nullptr;
}

// At an exact survey node the four bilinear taps collapse to one. Use
// the other three to look along the bank. A straight slope reaches zero
// at the measured shoreline when its run matches the signed distance.
inline Ground sample(const storage::Tile& tile, Projected& position) {
    const auto& grid = *tile.spec;
    const int x = int(position.east)-grid.west, z = grid.north-int(position.north);
    const int spacing = grid.spacing;
    const auto margin = std::min({x,z,grid.east()-int(position.east),int(position.north)-grid.south()});
    if (float(margin-spacing) < lod::region_blend_m) return atlas().sample(position);
    const auto center = std::size_t(z/spacing)*grid.cols + x/spacing;
    const auto original = tile.grid[center];
    const auto distance = [spacing](storage::Sample s) {
        return std::abs(float(s.coast)-code::coast_bias)*float(spacing)/code::coast_scale;
    };
    if (distance(original) > lod::shore_step_m) return cover::node(original,spacing);
    const float run = std::abs(float(original.height)) < lod::bank_height_m*code::height_scale
        ? lod::bank_run : lod::bluff_run;
    const auto error = [&](storage::Sample s) {
        return std::abs(distance(s)-std::abs(float(s.height))*run/code::height_scale);
    };
    auto best = original;
    const auto consider = [&](storage::Sample candidate, int dx, int dz) {
        if ((original.height < 0) != (candidate.height < 0) || error(candidate) >= error(best)) return;
        best = candidate;
        position = {double(grid.west+x+dx*spacing),double(grid.north-z-dz*spacing)};
    };
    const auto east = tile.grid[center+1], south = tile.grid[center+grid.cols];
    consider(east,1,0);
    consider(south,0,1);
    if (std::abs(original.coast-east.coast) > std::abs(original.coast-south.coast))
        consider(tile.grid[center-1],-1,0);
    else consider(tile.grid[center-grid.cols],0,-1);
    return cover::node(best,spacing);
}
} // namespace world::shoreline
