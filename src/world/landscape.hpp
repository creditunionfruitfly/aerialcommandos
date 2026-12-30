#pragma once
#include "publication.hpp"
#include "stream.hpp"
#include <engine/stage/stage.hpp>
#include <cstdint>
#include <memory>

namespace world {
namespace neighborhood { struct Pool; }
struct TerrainSurface {
    TerrainSurface();
    ~TerrainSurface();
    Stream stream;
    Rings rings;
    engine::stage::Model model;
    engine::stage::Object object;
    std::vector<Patch> displayed;
    Publication publication;
    std::unique_ptr<neighborhood::Pool> blocks;
    std::vector<engine::render::Vertex> scratch;
    std::uint64_t displayedRevision = 0;
    glm::vec3 shift{0.f};
    void load(engine::stage::Stage& stage, const std::filesystem::path& content);
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin);
    bool warm(engine::stage::Stage& stage, glm::vec3 position);

  private:
    bool publish(engine::stage::Stage& stage, Projected eye, float height, glm::vec3 origin);
};
} // namespace world
