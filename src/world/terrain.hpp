#pragma once
#include "geo.hpp"
#include "storage.hpp"

namespace world {
struct Ground {
    float elevation; // NAVD88 terrain or sea floor, signed metres
    float shore; // horizontal metres to shore, positive on water
    glm::vec3 tint;
};

class Atlas {
  public:
    void insert(storage::Tile&& tile);
    bool contains(const storage::Spec& spec) const;
    void evict(const storage::Spec& spec);
    void clear();
    std::uint32_t revision() const { return revision_; }
    std::size_t size() const { return entries_.size(); }
    Ground sample(Projected position) const;
    float floor(Projected position) const;

  private:
    struct Entry {
        storage::Tile tile;
        unsigned neighbors = 0;
    };
    std::vector<Entry> entries_;
    std::uint32_t revision_ = 0;

    void link();
    template<bool tint> Ground query(Projected position) const;
};
Atlas& atlas();
} // namespace world
