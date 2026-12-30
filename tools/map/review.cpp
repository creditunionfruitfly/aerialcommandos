// Offline handoff of the same static meshes used by Florida::load. review.py
// packs the data as GLB. No engine device, scene importer or window is needed.
#include "world/detail.hpp"
#include "world/stream.hpp"
#include "world/bayside.hpp"
#include "world/shoretrees.hpp"
#include "world/park.hpp"
#include "coasts.hpp"
#include "review-levels.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace {
using namespace world;
namespace r = engine::render;
static_assert(std::endian::native==std::endian::little);

class Review {
    std::ofstream file;
    bool measure;
    template<class T> void bytes(const T* p, std::size_t length) {
        static_assert(std::is_trivially_copyable_v<T>);
        if (length) file.write(reinterpret_cast<const char*>(p),std::streamsize(length*sizeof(T)));
    }
    template<class T> void put(const T& v) { bytes(&v,1); }
    void count(std::size_t n) { put(std::uint32_t(n)); }
    void name(std::string_view text) { count(text.size()); bytes(text.data(),text.size()); }

public:
    explicit Review(const char* output) : measure(std::string_view(output)=="--levels") {
        if (measure) return;
        file.exceptions(std::ios::badbit | std::ios::failbit);
        file.open(output,std::ios::binary);
    }
    void capture(std::string_view title, const r::Scene& scene, glm::vec3 delta=glm::vec3(0)) {
        if (measure) return review::levels(title,scene);
        name(title);
        put(delta);
        count(scene.textures.size());
        for (const auto& image : scene.textures) {
            const auto size=std::size_t(image.width)*image.height*4;
            if ((image.format!=r::Format::rgba8 && image.format!=r::Format::srgb8) || image.bytes.size()<size)
                throw std::runtime_error("Review expects resident RGBA textures");
            name(image.name);
            put(image.width); put(image.height);
            bytes(image.bytes.data(),size);
        }
        count(scene.draws.size());
        for (const auto& draw : scene.draws) {
            if (!draw.indexCount || scene.nodes.at(draw.node).world!=glm::mat4(1))
                throw std::runtime_error("Only static mesh batches can be reviewed");
            const auto& m=scene.materials.at(draw.material);
            name(m.name);
            put(m.base); put(m.emissive);
            put(m.metallic); put(m.roughness); put(m.normalScale); put(m.cutoff);
            put(m.albedo); put(m.normal); put(m.orm);
            put(std::uint32_t(m.blend)); put(std::uint32_t(m.doubleSided));
            put(draw.minimum); put(draw.maximum);

            const auto indices=std::span(scene.indices).subspan(draw.firstIndex,draw.indexCount);
            const auto [lo,hi]=std::ranges::minmax(indices);
            const auto vertices=std::span(scene.vertices).subspan(lo,hi-lo+1);
            count(vertices.size()); bytes(vertices.data(),vertices.size());
            count(indices.size());
            for (const auto i : indices) put(i-lo);
        }
    }
    void write(std::string_view district) {
        const auto planting=[&](std::string title, const detail::Planting& trees, glm::vec3 delta=glm::vec3(0)) {
            capture(title+" canopy",trees.canopy,delta);
            capture(title,trees.foliage,delta);
        };
        if (district=="tampa") {
            capture("Hillsborough waterfront",detail::waterfront());
            planting("River gardens",detail::vegetation(tampa::river::gardens()));
            capture("Downtown",detail::downtown());
            capture("Rooftops",detail::rooftops());
        } else if (district=="skyway") {
            unsigned stay=0;
            const auto bridge=detail::bridge(&stay);
            if (bridge.materials.at(bridge.draws.at(stay).material).name!="Sunlit stays")
                throw std::runtime_error("Wrong range selected for Skyway stays");
            capture("Skyway",bridge);
            if (measure) capture("Filtered stays",detail::stayCover());
            capture("Crossing details",detail::bridgeFinish());
            planting("Approach trees",detail::vegetation(tampa::shadeTrees()),tampa::groveCenter()-tampa::bridge());
        } else if (district=="fort") {
            capture("Fort Loofah",detail::island());
            capture("Facilities",detail::buildings());
            planting("Airfield planting",detail::vegetation());
            capture("Spring",detail::bathhouse(),coasts::spring);
            capture("Spring garden",detail::garden(),coasts::spring);
        } else if (district=="eola") {
            capture("Lake Eola",detail::eolaPark());
            planting("Lake park",detail::vegetation(eola::trees()));
            const auto relative=eola::reference-eola::center;
            capture("Central district",detail::lakefront(),relative);
            capture("Roofs",detail::lakefrontRoofs(),relative);
        } else throw std::invalid_argument("Unknown district");
        if (!measure) {
            name({});
            file.close();
        }
    }
};
} // namespace

int main(int argc,char** argv) try {
    if (argc!=4) throw std::invalid_argument("Run tools/map/review.py to export a district");
    // Load the same initial terrain as Florida::load before placing scenery.
    world::Stream stream;
    stream.load(argv[3]);
    Review(argv[2]).write(argv[1]);
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
