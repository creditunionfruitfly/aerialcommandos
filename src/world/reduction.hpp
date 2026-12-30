#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace world::detail {
// Edits are ordered ranges of complete triangles. Gaps retain their original
// indices. Every level addresses the same textured vertices as the close view.
struct Reduction {
    std::vector<std::uint32_t> indices;
    std::size_t cursor = 0;
    float error = 0;

    void copy(std::span<const std::uint32_t> source, std::size_t end) {
        if (end < cursor || end > source.size() || end % 3)
            throw std::logic_error("Scenery reduction crosses an earlier range");
        const auto keep = source.subspan(cursor,end-cursor);
        indices.insert(indices.end(),keep.begin(),keep.end());
        cursor = end;
    }
    void replace(std::span<const std::uint32_t> source, std::size_t begin, float bound, auto replacement) {
        if (source.size() % 3 || !(bound > 0))
            throw std::logic_error("Scenery reduction needs complete faces and a positive error bound");
        copy(source,begin);
        replacement([&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
            indices.push_back(a);
            indices.push_back(b);
            indices.push_back(c);
        });
        cursor = source.size();
        error = std::max(error,bound);
    }
};
} // namespace world::detail
