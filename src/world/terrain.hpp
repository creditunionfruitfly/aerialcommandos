#pragma once
#include "geo.hpp"
#include "storage.hpp"
#include <glm/vec4.hpp>

// Only the two players can see a renderer checkout. Keep the CPU tools
// engine-free, including on machines that happen to have an installed SDK.
#if defined(CAPY_WORLD_PLAYER) && __has_include(<engine/world/tiles.hpp>)
#include <engine/world/tiles.hpp>
#define CAPY_WORLD_PAGES 1
#else
#define CAPY_WORLD_PAGES 0
#endif

namespace world {
struct Ground {
    float elevation; // NAVD88 terrain or sea floor, signed metres
    float shore; // horizontal metres to shore, positive on water
    glm::vec3 tint;
    glm::vec4 layers{1,0,0,0}; // mineral, organic, wetland and built
    float woody = 0; // NLCD 90 share within wetland, kept out of the open reed beds
};

class Atlas {
  public:
    Atlas();
    void insert(storage::Tile&& tile);
    // Borrow only until the next stream update.
    const storage::Tile* resident(const storage::Spec& spec) const;
    bool contains(const storage::Spec& spec) const { return resident(spec) != nullptr; }
    void evict(const storage::Spec& spec);
    void clear();
    std::uint32_t revision() const { return revision_; }
    std::size_t size() const;
    Ground sample(Projected position) const;
    float floor(Projected position) const;

    // One transfer and one validation at a time. Retain the prior grid until
    // a new one passes size, checksum and shared-edge checks.
    bool request(const storage::Spec& spec);
    void cancel();
    storage::Progress stage(storage::Tile&& tile);
    storage::Progress advance();
#if CAPY_WORLD_PAGES
    std::optional<Hit> raycast(glm::vec3 start, glm::vec3 direction, float range) const;
#endif

  private:
#if CAPY_WORLD_PAGES
    struct Values {
        std::size_t size(const storage::Tile& tile) const;
        double operator()(const storage::Tile& tile, std::size_t i) const;
        bool equal(const storage::Tile& a, std::size_t i, const storage::Tile& b, std::size_t j) const;
    };
    engine::world::TileSet<storage::Tile, Values> pool_;
    std::vector<engine::world::TileDemand> wanted_;
    std::optional<engine::world::Ticket> ticket_;
    void forget(std::uint64_t id);
#else
    struct Entry {
        storage::Tile tile;
        unsigned neighbors = 0;
    };
    std::vector<Entry> entries_;
    void link();
#endif
    std::uint32_t revision_ = 0;
    template<bool tint> Ground query(Projected position) const;
};
Atlas& atlas();
namespace eola {
bool inlandWater(Projected point);
}
} // namespace world
