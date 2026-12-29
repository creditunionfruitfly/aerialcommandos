#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace world::storage {
enum class Ring { base, region, theater };

struct Spec {
    std::string_view id;
    Ring ring;
    int west, north, cols, rows, spacing;
    std::uint32_t bytes, checksum;
    bool photo() const { return ring == Ring::theater; }
    int east() const { return west + (cols - 1) * spacing; }
    int south() const { return north - (rows - 1) * spacing; }
    std::string filename() const;
};

std::span<const Spec> catalog();
std::vector<std::uint8_t> read(const std::filesystem::path& path, const Spec& spec);

struct Sample {
    std::int16_t height;
    std::uint8_t land, coast;
    bool operator==(const Sample&) const = default;
};
static_assert(sizeof(Sample) == 4);

struct Tile {
    const Spec* spec = nullptr;
    std::vector<Sample> grid;
    std::vector<std::uint16_t> photo;
};

enum class Progress { more, complete, invalid };

// One incremental decoder per in-flight request. Source bytes and the catalog
// entry remain owned by the caller through the last step. Only release a tile
// after Progress::complete, including the encoded payload checksum.
class Reader {
  public:
    bool begin(const Spec& spec, std::span<const std::uint8_t> source);
    Progress step();
    Tile release();

  private:
    Tile tile_;
    std::span<const std::uint8_t> rest_;
    std::vector<std::uint8_t> strip_;
    std::uint32_t row_ = 0, stripRows_ = 0, crc_ = 0;
    Progress state_ = Progress::invalid;
};
} // namespace world::storage
