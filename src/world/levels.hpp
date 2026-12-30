#pragma once
#include "detail.hpp"
#include "reduction.hpp"

namespace world::detail {
struct Layered : Batch {
    Reduction middle, distant;
    std::size_t mark() const { return mesh.indices.size(); }

    // Changes to the intermediate view carry through to the distant one.
    void simplify(std::size_t first, float bound, auto replacement) {
        middle.replace(mesh.indices,first,bound,replacement);
        distant.replace(mesh.indices,first,bound,replacement);
    }
    void closeOnly(std::size_t first, float bound) {
        simplify(first,bound,[](auto) {});
    }
    void omitDistant(std::size_t first, float bound) {
        distant.replace(mesh.indices,first,bound,[](auto) {});
    }

    // Remove alternate radial samples. The sagitta of the larger end
    // bounds the surface error along the full tapered shaft, caps included.
    void spindle(vec3 a, vec3 b, float r0, float r1, vec3 tint, int count, bool ends = false) {
        const auto first = next();
        const auto begin = mark();
        rod(a,b,r0,r1,tint,count,ends);
        if (count < 6 || count % 2) return;
        const auto error = std::max(r0,r1)*(1.f-std::cos(turn/float(count)));
        simplify(begin,error,[&](auto emit) { tube(first,count,ends,2,emit); });
    }
};

// MeshBuilder appends each batch once with its vertex indices rebased.
// Mirror that offset for its optional index lists. Stage chooses the view
// and shadow levels independently, including at a different camera FOV.
class Levels {
    std::vector<engine::render::DrawLevel> levels;
    std::vector<std::uint32_t> indices;
    std::uint32_t draw = 0, base = 0;

  public:
    MeshBuilder mesh;
    void add(Layered& batch, const MeshBuilder::MaterialId& material) {
        const auto full = batch.mark();
        if (!full) return;
        auto previous = full;
        for (auto* level : {&batch.middle, &batch.distant}) {
            if (level->error <= 0) continue;
            level->copy(batch.mesh.indices,full);
            const auto count = level->indices.size();
            if (!count || count >= previous) continue;
            levels.push_back({draw, std::uint32_t(indices.size()), std::uint32_t(count), level->error});
            for (const auto index : level->indices) indices.push_back(base + index);
            previous = count;
        }
        ++draw;
        base += batch.next();
        mesh.mesh(std::move(batch.mesh),material);
    }
    void add(Layered& batch, engine::render::Material surface, MeshBuilder::Maps maps = {}) {
        if (batch.mark()) add(batch,mesh.material(std::move(surface),maps));
    }
    Scene finish() {
        auto scene = mesh.finish();
        scene.levels = std::move(levels);
        scene.levelIndices = std::move(indices);
        return scene;
    }
};
} // namespace world::detail
