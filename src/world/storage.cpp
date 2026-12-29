#include "storage.hpp"
#include "inflate.hpp"
#include "tile_encoding.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
#include <utility>

namespace world::storage {
namespace {
using Bytes = std::span<const std::uint8_t>;
#include "catalog.inc"

std::uint32_t little(Bytes bytes, unsigned first, unsigned count) {
    std::uint32_t result = 0;
    for (unsigned i = 0; i < count; ++i)
        result |= std::uint32_t(bytes[first + i]) << (i * 8);
    return result;
}

std::uint32_t update(std::uint32_t crc, Bytes next) {
    static constexpr auto table = [] {
        std::array<std::uint32_t, 256> values{};
        for (unsigned i = 0; i < values.size(); ++i) {
            std::uint32_t value = i;
            for (unsigned bit = 0; bit < 8; ++bit)
                value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0u);
            values[i] = value;
        }
        return values;
    }();
    for (auto byte : next) crc = table[(crc ^ byte) & 255u] ^ (crc >> 8);
    return crc;
}
} // namespace

std::span<const Spec> catalog() { return grids; }
std::string Spec::filename() const { return std::string(id) + ".tile"; }

std::vector<std::uint8_t> read(const std::filesystem::path& path, const Spec& spec) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() != std::streamoff(spec.bytes)) return {};
    file.seekg(0);
    std::vector<std::uint8_t> contents(spec.bytes);
    if (!file.read(reinterpret_cast<char*>(contents.data()), std::streamsize(contents.size()))) return {};
    return contents;
}

bool Reader::begin(const Spec& spec, Bytes source) {
    constexpr auto headerBytes = 32u;
    state_ = Progress::invalid;
    tile_ = {};
    rest_ = {};
    // Allocate from trusted, compiled dimensions only. No lengths embedded in
    // a download can extend its declared rows, compressed size or channel count.
    if (source.size() != spec.bytes || source.size() < headerBytes || spec.cols <= 1 || spec.rows <= 1 ||
        spec.cols > grids[0].cols || spec.rows > grids[0].rows || spec.spacing <= 0) return false;
    const auto u16 = [&](unsigned i) { return little(source, i, 2); };
    const auto u32 = [&](unsigned i) { return little(source, i, 4); };
    const auto columns = std::uint32_t(spec.cols), rows = std::uint32_t(spec.rows);
    const auto channels = spec.photo() ? 6u : 4u;
    stripRows_ = std::uint32_t(tile_encoding::strip_samples) / columns;
    if (source[0] != 'F' || source[1] != 'L' || source[2] != 'A' || source[3] != '1' ||
        source[4] != unsigned(tile_encoding::format_version) || source[5] != channels ||
        u16(6) != std::uint32_t(spec.spacing) || u32(8) != std::uint32_t(spec.west) ||
        u32(12) != std::uint32_t(spec.north) || u16(16) != columns || u16(18) != rows ||
        stripRows_ == 0 || u16(20) != stripRows_ || u16(22) != 0 ||
        u32(24) != rows * columns * channels || u32(28) != spec.checksum) return false;
    rest_ = source.subspan(headerBytes);
    row_ = 0;
    crc_ = 0xffffffffu;
    tile_.spec = &spec;
    tile_.grid.reserve(columns * rows);
    if (spec.photo()) tile_.photo.reserve(columns * rows);
    strip_.resize(stripRows_ * columns * channels);
    state_ = Progress::more;
    return true;
}

Progress Reader::step() {
    if (state_ != Progress::more) return state_;
    state_ = Progress::invalid;
    if (rest_.size() < 4) return state_;
    const std::size_t length = little(rest_, 0, 4);
    if (length > rest_.size() - 4) return state_;
    const auto& spec = *tile_.spec;
    const auto rows = std::min(stripRows_, std::uint32_t(spec.rows) - row_);
    const auto count = rows * std::uint32_t(spec.cols);
    auto decoded = std::span(strip_).first(std::size_t(count) * (spec.photo() ? 6u : 4u));
    if (!inflate(rest_.subspan(4, length), decoded)) return state_;
    crc_ = update(crc_, rest_.first(4 + length));
    rest_ = rest_.subspan(4 + length);
    for (unsigned start = 0; start < count; start += unsigned(spec.cols)) {
        std::uint16_t value = 0;
        for (unsigned i = start; i < start + unsigned(spec.cols); ++i) {
            const auto bits = unsigned(decoded[i]) | (unsigned(decoded[i + count]) << 8);
            const auto delta = (bits >> 1) ^ (0u - (bits & 1u));
            value = std::uint16_t(value + delta);
            tile_.grid.push_back({std::bit_cast<std::int16_t>(value), decoded[i + 2*count], decoded[i + 3*count]});
            if (spec.photo())
                tile_.photo.push_back(std::uint16_t(unsigned(decoded[i + 4*count]) | (unsigned(decoded[i + 5*count]) << 8)));
        }
    }
    row_ += rows;
    if (row_ < unsigned(spec.rows)) state_ = Progress::more;
    else if (rest_.empty() && ~crc_ == spec.checksum) state_ = Progress::complete;
    return state_;
}

Tile Reader::release() {
    if (state_ != Progress::complete) return {};
    state_ = Progress::invalid;
    return std::exchange(tile_, {});
}
} // namespace world::storage
