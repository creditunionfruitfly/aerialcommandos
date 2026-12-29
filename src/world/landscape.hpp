#pragma once
#include "rings.hpp"
#include "stream.hpp"
#include <engine/stage/stage.hpp>
#include <cstdint>

namespace world {
struct TerrainSurface {
    Stream stream;
    Rings rings;
    engine::stage::Model model;
    engine::stage::Object object;
    std::vector<Patch> displayed;
    std::vector<std::uint32_t> revisions;
    std::vector<engine::render::Vertex> scratch;
    std::uint64_t displayedRevision = 0;
    glm::vec3 shift{};
    void load(engine::stage::Stage& stage, const std::filesystem::path& content);
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin);
};
} // namespace world
