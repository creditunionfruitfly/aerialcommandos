#include "assets.hpp"
#include "world/inflate.hpp"
#include "world/eola.hpp"
#include "world/skyline.hpp"
#include "world/tampa.hpp"
#include "tile_encoding.hpp"
#include "world/storage.hpp"
#include "orlando_grade.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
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

void district(const Tile& tile) {
    namespace grade = orlando_grade;
    const auto& t = *tile.spec;
    const auto path = world::test::directory().parent_path().parent_path() / "data/world/orlando.relief";
    std::ifstream file(path,std::ios::binary);
    require(file.is_open() && t.spacing == int(grade::step_m), "Missing or misaligned city heights");
    const int x = int(grade::west_m) - t.west, z = t.north - int(grade::north_m);
    require(x >= 0 && z >= 0 && x % t.spacing == 0 && z % t.spacing == 0, "City origin off grid");
    for (int row = 0; row < int(grade::side); ++row) {
        for (int col = 0; col < int(grade::side); ++col) {
            const auto index = (row + z/t.spacing)*t.cols + col + x/t.spacing;
            const auto sample = tile.grid.at(std::size_t(index));
            const int high = file.get(), low = file.get();
            require(high >= 0 && low >= 0 && (high & 127)*256 + low == sample.height &&
                    (high >= 128) == (sample.land == 11), "City relief disagrees with the flight survey");
        }
    }
    require(file.peek() == std::char_traits<char>::eof(), "Unexpected city samples");
}

// Compare the added low masses and outer tree sites with the actual
// survey, even if another tile is resident in the game when we arrive.
void perimeter(const Tile& tile,glm::vec3 origin,const world::urban::Plan& plan,
               std::span<const glm::vec3> crowns) {
    const auto& t=*tile.spec;
    const auto index=[&](glm::vec3 offset) {
        const auto at=world::projected(origin+offset,world::fort());
        const auto x=std::lround((at.east-t.west)/t.spacing);
        const auto y=std::lround((t.north-at.north)/t.spacing);
        require(x>=0 && x<t.cols && y>=0 && y<t.rows,"Perimeter extends outside the survey");
        return std::size_t(y)*std::size_t(t.cols)+std::size_t(x);
    };
    for (const auto& lot : plan.perimeter) {
        const world::urban::Building block(lot);
        for (const auto& road : plan.streets)
            require(road.gap(lot.center)>.5f*glm::length(lot.size),"Low block in a mapped road");
        unsigned built=0;
        for (int z=-2;z<=2;++z) {
            for (int x=-2;x<=2;++x) {
                const auto at=block.at(lot.size*glm::vec2(x,z)*.25f,0);
                const auto& q=tile.grid.at(index(at));
                require(q.land!=11 && q.height>0 && q.height/tile_encoding::height_scale<block.roof(),
                        "Low block in water or hidden under the terrain");
                built+=unsigned(q.land>=22 && q.land<=24);
            }
        }
        require(built*4>=25*3,"Low block lacks developed cover");
    }
    for (const auto& point : crowns) {
        const auto k=index(world::detail::horizontal(glm::vec2(point)));
        const auto photo=tile.photo.at(k);
        const auto& q=tile.grid.at(k);
        const int r=(photo>>11)*8, g=((photo>>5)&63)*4, b=(photo&31)*8;
        require(g>=std::max(r,b)+5 && q.land!=11 && q.height>0,"Outer canopy lost its dry green cover");
    }
    std::cout<<t.id<<" survey checked "<<plan.perimeter.size()<<" low blocks and "
             <<crowns.size()<<" outer tree sites\n";
}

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
    if (descriptor.id == "tampa")
        perimeter(tile,world::tampa::city(),world::urban::bayPlan,world::urban::bay::crowns);
    if (descriptor.id == "lake-eola") {
        perimeter(tile,world::eola::reference,world::urban::lakePlan,world::urban::inland::crowns);
        district(tile);
        bool surface = false;
        for (std::size_t i = 0; i < tile.grid.size(); ++i) {
            require(tile.grid[i].height > 0, "Elevated Orlando lake cut down to sea level");
            if (tile.grid[i].land == 11 && tile.photo.at(i)) surface = true;
        }
        require(surface, "Missing inland lake color");
    }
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
