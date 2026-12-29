#pragma once
#include "detail.hpp"
#include "surface.hpp"
#include <bit>
#include <vector>

namespace world::detail {
namespace surf = surface;

inline float noise(int x, int z) {
    return float(mixBits(std::uint32_t(x) + std::uint32_t(z) * 0x9e3779b9u) >> 8) / float(1 << 24) - .5f;
}

inline float periodic(vec2 st, int cells) {
    st *= float(cells);
    const int x = int(st.x), z = int(st.y);
    const int u = (x + 1) % cells, v = (z + 1) % cells;
    const vec2 t = glm::smoothstep(vec2(0), vec2(1), glm::fract(st));
    return std::lerp(std::lerp(noise(x, z), noise(u, z), t.x),
                     std::lerp(noise(x, v), noise(u, v), t.x), t.y);
}

inline std::uint8_t channel(float value) {
    return std::uint8_t(.5f + 255.f * std::clamp(value, 0.f, 1.f));
}

inline MeshBuilder::Maps finishMaps(MeshBuilder& builder, engine::render::Texture& color,
                                    engine::render::Texture& normals, engine::render::Texture& orm) {
    const auto extent = color.width;
    // Area-average complete mip chains. A normal is normalized after sampling.
    for (auto* t : {&color, &normals, &orm}) {
        auto& bytes = t->bytes;
        for (unsigned size = extent; size > 1; size /= 2) {
            const auto first = bytes.size() - size * size * 4;
            for (unsigned y = 0; y < size; y += 2) {
                for (unsigned x = 0; x < size; x += 2) {
                    for (unsigned k = 0; k < 4; ++k) {
                        const auto i = first + 4 * (y * size + x) + k;
                        const auto j = i + 4 * size;
                        const auto mean = (bytes[i] + bytes[j] + bytes[i + 4] + bytes[j + 4] + 2) / 4;
                        bytes.push_back(std::uint8_t(mean));
                    }
                }
            }
        }
    }
    return {.albedo = builder.texture(std::move(color)), .normal = builder.texture(std::move(normals)),
            .orm = builder.texture(std::move(orm))};
}

// PBR detail generated once at load. Coarse variation belongs to the geometry,
// while these periodic near-field textures add aggregate, joints and relief.
inline MeshBuilder::Maps aggregate(MeshBuilder& builder, unsigned extent, bool pavement) {
    using namespace engine::render;
    const unsigned levels = std::bit_width(extent);
    std::vector<float> heights(extent * extent);
    Texture color{pavement ? "Road grit" : "Grass tufts", extent, extent, levels, Format::srgb8, {}};
    Texture normals{pavement ? "Tar chips" : "Thatch", extent, extent, levels, Format::rgba8, {}};
    Texture orm{pavement ? "Road polish" : "Soil moisture", extent, extent, levels, Format::rgba8, {}};
    const auto reserve = std::size_t(extent) * extent * 6;
    for (auto* t : {&color, &normals, &orm}) t->bytes.reserve(reserve);
    const int joint = int(extent) / int(surf::seam_interval);
    for (unsigned z = 0; z < extent; ++z) {
        for (unsigned x = 0; x < extent; ++x) {
            const vec2 point = vec2(x, z) / float(extent);
            float value = surf::grain_weight * noise(int(x), int(z));
            // Turf uses mesh-scale fields for broad color. Keeping large
            // contrasts out of its repeating grain prevents an aerial grid.
            for (int layer = pavement ? 0 : 2; layer < 3; ++layer)
                value += surf::noise_weights[layer] * periodic(point, int(surf::noise_cells[layer]));
            const bool seam = pavement && float(std::min(int(x) % joint, int(z) % joint)) < surf::seam_width_px;
            const float lightness = (seam ? surf::seam_value : 1.f) *
                                    ((pavement ? surf::asphalt_bias : surf::grass_bias) + value);
            const auto c = channel(std::sqrt(std::max(0.f, lightness)));
            color.bytes.insert(color.bytes.end(), {c, c, c, 255});
            heights[z * extent + x] = lightness;
            const auto ambient = channel(seam ? surf::seam_value : 1.f);
            const auto rough = channel(surf::rough_bias + surf::rough_variation * value);
            orm.bytes.insert(orm.bytes.end(), {ambient, rough, 0, 255});
        }
    }
    const auto sample = [&](unsigned x, unsigned y) {
        return heights[(y % extent) * extent + x % extent];
    };
    for (unsigned y = 0; y < extent; ++y) {
        for (unsigned x = 0; x < extent; ++x) {
            const auto dx = sample(x + extent - 1, y) - sample(x + 1, y);
            const auto dy = sample(x, y + extent - 1) - sample(x, y + 1);
            const vec3 n = glm::normalize(vec3(dx, dy, 1)) * .5f + .5f;
            normals.bytes.insert(normals.bytes.end(), {channel(n.x), channel(n.y), channel(n.z), 255});
        }
    }
    return finishMaps(builder, color, normals, orm);
}
} // namespace world::detail
