#include "assets.hpp"
#include "world/inflate.hpp"
#include "world/storage.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace world::storage;
using Byte = std::uint8_t;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void codec() {
    // "Florida map" in RFC 1950 streams produced independently by zlib, levels 0 and 6.
    constexpr std::array<Byte, 22> raw{120,1,1,11,0,244,255,70,108,111,114,105,100,97,32,109,97,112,24,209,4,32};
    constexpr std::array<Byte, 19> fixed{120,156,115,203,201,47,202,76,73,84,200,77,44,0,0,24,209,4,32};
    for (auto bytes : {std::span<const Byte>(raw), std::span<const Byte>(fixed)}) {
        std::array<Byte, 11> out{};
        require(inflate(bytes, out), "Reference inflate failed");
        require(std::string(out.begin(), out.end()) == "Florida map", "Incorrect inflate output");
        for (std::size_t n = 0; n < bytes.size(); ++n)
            require(!inflate(bytes.first(n), out), "Accepted a truncated stream");
        require(!inflate(bytes, std::span(out).first(10)), "Output overflow");
        std::array<Byte, 12> longOut{};
        require(!inflate(bytes, longOut), "Output underfill");
        std::vector<Byte> extra(bytes.begin(), bytes.end());
        extra.insert(extra.end() - 4, 0);
        require(!inflate(extra, out), "Extra data in deflate body");
        auto wrong = std::vector<Byte>(bytes.begin(), bytes.end());
        wrong.back() ^= 1;
        require(!inflate(wrong, out), "Corrupted Adler-32 accepted");
        wrong.assign(bytes.begin(), bytes.end());
        wrong[2] = 7;
        require(!inflate(wrong, out), "Reserved deflate block accepted");
    }
}

struct Pixel {
    Sample sample;
    std::uint16_t photo;
    bool operator==(const Pixel&) const = default;
};

struct Edges {
    std::vector<Pixel> west, east, north, south;
    const Spec* spec;
};

Edges checkTile(const Spec& descriptor, const std::filesystem::path& path) {
    auto source = read(path, descriptor);
    Reader reader;
    require(source.size() == descriptor.bytes, "Missing or truncated tile");
    require(!reader.begin(descriptor, std::span(source).first(source.size() - 1)), "Short file accepted");
    for (std::size_t i = 0; i < 32; ++i) {
        source[i] ^= 1;
        require(!reader.begin(descriptor, source), "Invalid tile header accepted");
        source[i] ^= 1;
    }
    require(reader.release().grid.empty(), "Invalid tile published");
    const auto first = source[35];
    source[35] = 255;
    require(reader.begin(descriptor, source) && reader.step() == Progress::invalid, "Strip length escaped its input");
    source[35] = first;
    source[36] ^= 1;
    require(reader.begin(descriptor, source) && reader.step() == Progress::invalid, "Invalid strip payload accepted");
    source[36] ^= 1;
    require(reader.begin(descriptor, source), "Header check failed");
    require(reader.release().grid.empty(), "Partial tile published");
    while (reader.step() == Progress::more) {}
    require(reader.step() == Progress::complete, "Tile checksum failed");
    const auto tile = reader.release();
    require(reader.release().grid.empty(), "Tile was published twice");
    const auto width = std::size_t(descriptor.cols), height = std::size_t(descriptor.rows);
    require(tile.grid.size() == width * height, "Wrong sample count");
    require(tile.photo.size() == (descriptor.photo() ? width * height : 0), "Wrong image size");
    const auto get = [&](std::size_t i) {
        return Pixel{tile.grid[i], tile.photo.empty() ? std::uint16_t(0) : tile.photo[i]};
    };
    Edges edges{{}, {}, {}, {}, &descriptor};
    for (std::size_t i = 0; i < width; ++i) {
        edges.north.push_back(get(i));
        edges.south.push_back(get(i + (height - 1) * width));
    }
    for (std::size_t i = 0; i < height; ++i) {
        edges.west.push_back(get(i * width));
        edges.east.push_back(get((i + 1) * width - 1));
    }
    return edges;
}
} // namespace

int main() {
    codec();
    if (!world::test::available()) return 0;
    const auto directory = world::test::directory();
    std::vector<Edges> grids;
    for (const auto& descriptor : world::storage::catalog()) {
        const auto path = directory / descriptor.filename();
        grids.push_back(checkTile(descriptor, path));
    }
    unsigned seams = 0;
    for (const auto& a : grids) {
        for (const auto& b : grids) {
            if (a.spec->ring != b.spec->ring) continue;
            if (a.spec->east() == b.spec->west && a.spec->north == b.spec->north) {
                require(a.east == b.west, "East and west tile edges disagree");
                ++seams;
            }
            if (a.spec->south() == b.spec->north && a.spec->west == b.spec->west) {
                require(a.south == b.north, "North and south tile edges disagree");
                ++seams;
            }
        }
    }
    require(seams > 0, "No adjacent tiles");
    std::cout << grids.size() << " tile payloads, " << seams << " shared borders verified\n";
}
