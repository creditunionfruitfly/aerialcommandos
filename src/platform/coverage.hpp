#pragma once
#include "world/storage.hpp"
#include "world/stream.hpp"
#include <engine/render/profile.hpp>
#include <algorithm>
#include <cstdint>
#ifdef __EMSCRIPTEN__
#include <emscripten/heap.h>
#endif

namespace platform {
// Keep arrivals in the same row as the frame timings that ./dev measure
// records. The manifest and catalog use the same order. Zero means unknown.
inline void recordCoverage(std::uint64_t displayed) {
    auto* recording = engine::render::Profiler::active();
    if (!recording) return;
    const auto& status = world::streaming();
    const auto tiles = world::storage::catalog();
    const auto found = std::ranges::find(tiles, status.acceptedTile, &world::storage::Spec::id);
    const auto key = found == tiles.end() ? 0u : unsigned(found - tiles.begin()) + 1u;
    recording->count("Tile revision", status.tileRevision);
    recording->count("Tile number", key);
    recording->count("Ground revision", double(displayed));
    if (status.misses) recording->count("Tile misses", status.misses);
#ifdef __EMSCRIPTEN__
    recording->count("Wasm bytes", double(emscripten_get_heap_size()));
#endif
}
} // namespace platform
