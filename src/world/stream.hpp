#pragma once
#include "terrain.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace world {
struct StreamStatus {
    unsigned resident{}, pending{}, misses{};
    std::string lastMiss;
};

const StreamStatus& streaming();

// One request, one bounded decoder and a fixed number of live grids. The stage
// and all queries continue to use their resident parents while a child loads.
class Stream {
  public:
    using Report = std::function<void(std::string_view)>;
    Stream();
    ~Stream();
    void load(const std::filesystem::path& content);
    void reportTo(Report report);
    void update(Projected eye);

  private:
    struct State;
    std::unique_ptr<State> state_;
};
} // namespace world
