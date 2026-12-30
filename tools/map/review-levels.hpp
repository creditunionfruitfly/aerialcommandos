#pragma once
#include "world_review.hpp"
#include <engine/stage/stage.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace review {
namespace r = engine::render;
namespace cfg = world_review;

inline void faces(const r::Scene& scene, std::span<const std::uint32_t> indices,
                  std::uint32_t low, std::uint32_t high) {
    for (std::size_t i=0; i<indices.size(); i+=3) {
        const auto vertex = [&](unsigned j) -> const r::Vertex& {
            const auto n=indices[i+j];
            if (n<low || n>high) throw std::runtime_error("Detail indices left their material batch");
            return scene.vertices.at(n);
        };
        const auto& a=vertex(0);
        const auto& b=vertex(1);
        const auto& c=vertex(2);
        const auto u=b.uv-a.uv, v=c.uv-a.uv;
        if (!(std::abs(u.x*v.y-u.y*v.x)>0)) throw std::runtime_error("Collapsed scenery UVs");
        const auto n=glm::cross(b.position-a.position,c.position-a.position);
        if (!(glm::dot(n,a.normal+b.normal+c.normal)>0))
            throw std::runtime_error("Degenerate or inverted scenery triangle");
    }
}

inline void levels(std::string_view title, const r::Scene& scene) {
    r::checkLevels(scene);
    for (std::size_t i=0; i<scene.draws.size(); ++i) {
        const auto& d=scene.draws[i];
        const auto full=std::span(scene.indices).subspan(d.firstIndex,d.indexCount);
        const auto [first,last]=std::ranges::minmax(full);
        faces(scene,full,first,last);
        auto count=d.indexCount;
        for (const auto& level : scene.levels) {
            if (level.draw!=i) continue;
            if (level.indexCount>=count) throw std::runtime_error("Detail level did not reduce triangles");
            count=level.indexCount;
            faces(scene,std::span(scene.levelIndices).subspan(level.firstIndex,count),first,last);
        }
    }

    // Drive the real stage policy, including its refinement hysteresis. This
    // measures selection before frustum culling, independently for each model.
    engine::stage::Stage stage;
    (void)stage.spawn(stage.load(r::Scene(scene),std::string(title)));
    const auto policy=stage.policy();
    const auto projection=glm::perspectiveRH_ZO(glm::radians(cfg::vertical_fov_deg),
                                                cfg::width/cfg::height,cfg::near_m,cfg::far_m);
    // An oblique climb can take the eye past outlying objects. The
    // projected size of each one follows its own absolute clip depth.
    // A smaller windsock can refine while a hangar is already receding.
    struct Sample { float depth; unsigned indices; };
    std::vector<Sample> previous(stage.scene().draws.size());
    const auto sample = [&](float height) {
        const glm::vec3 eye(0,height,cfg::south_ratio*height);
        const auto vp=projection*glm::lookAtRH(eye,glm::vec3(0),glm::vec3(0,1,0));
        policy.begin({.viewProjection=vp,.screen={cfg::width,cfg::height,0,0},.eyeTime={eye,0}},r::Frustum{vp});
        unsigned total=0;
        const auto& resident=stage.scene();
        for (unsigned i=0; i<resident.draws.size(); ++i) {
            const auto& draw=resident.draws[i];
            const auto& material=resident.materials.at(draw.material);
            r::DrawStyle style{material.base,material.emissive};
            policy.configure(i,material,style);
            if (!style.visible) continue;
            const auto indices=style.indexCount ? style.indexCount : draw.indexCount;
            const auto center=(draw.minimum+draw.maximum)*.5f;
            const float depth=std::abs((vp*glm::vec4(center,1)).w);
            const auto prior=previous[i];
            if (prior.indices && ((depth>prior.depth && indices>prior.indices)
                              || (depth<prior.depth && indices<prior.indices)))
                throw std::runtime_error("Inverted level change on "+material.name);
            previous[i]={depth,indices};
            total+=indices;
        }
        if (!total || total>scene.indices.size()) throw std::runtime_error("Invalid stage index count");
        return total/3;
    };
    std::cout<<title<<" | "<<scene.vertices.size()<<" vertices, "<<scene.levels.size()<<" levels";
    for (float h : {cfg::cruise_m,cfg::high_m,cfg::approach_m,cfg::pass_m})
        std::cout<<" | "<<h<<" m "<<sample(h);
    std::cout<<'\n';
    for (bool climb : {true,false}) {
        for (unsigned i=1; i<=unsigned(cfg::sweep_samples); ++i) {
            const float t=float(i)/cfg::sweep_samples;
            (void)sample(std::lerp(cfg::pass_m,cfg::cruise_m,climb?t:1-t));
        }
    }
}
} // namespace review
