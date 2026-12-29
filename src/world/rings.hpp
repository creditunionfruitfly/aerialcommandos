#pragma once
#include "geo.hpp"
#include <array>
#include <cstddef>
#include <vector>

namespace world {
// Projected metres, with x east and z south from the chart's northwestern
// corner. All patch addresses remain integers when the render origin moves.
struct Patch {
    int x{}, z{}, step{};
    std::array<int, 4> edges{}; // neighboring grid spacing, west, east, north, south
    bool operator==(const Patch&) const = default;
    int width() const;
    bool contains(int east, int south) const;
    Projected point(int i, int j) const;
};

class Rings {
  public:
    void reset(Projected eye, float altitude);
    // One split or merge per call. Even after a teleport the old leaves cover
    // the full state while the detail budget catches up with the pilot.
    bool advance(Projected eye, float altitude);
    std::span<const Patch> patches() const { return leaves_; }
    std::size_t count() const { return live_; }
    unsigned levelCount() const;

  private:
    struct Focus { int x, z, height; };
    std::vector<Patch> leaves_;
    std::size_t live_ = 0;
    Focus previous_{};
    bool settled_ = false;
    void neighbors();
    static Focus focus(Projected eye, float altitude);
    static bool refine(Patch p, Focus at);
    void initial(Patch patch, Focus at);
    std::size_t slotAt(int x, int z) const;
};
} // namespace world
