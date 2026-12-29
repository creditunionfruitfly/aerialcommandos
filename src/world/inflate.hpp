#pragma once
#include <cstdint>
#include <span>

namespace world::storage {
// A tile strip is one complete zlib stream. The caller supplies an exact,
// bounded output range. Neither the window nor the output grows from file data.
bool inflate(std::span<const std::uint8_t> stream, std::span<std::uint8_t> output);
} // namespace world::storage
