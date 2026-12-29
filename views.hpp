#pragma once
#include "clipping.hpp"
#include "loofah.hpp"
#include "sim/flight.hpp"
#include <engine/render/camera-director.hpp>

class Views {
    enum class View { chase, title };
    const engine::camera::Lens lens = engine::camera::Lens{.frame = loofah::min_aspect}.fov(glm::radians(loofah::fov_deg));

  public:
    engine::camera::Director cameras;

    Views() {
        cameras.nearClip = clipping::near_m;
        cameras.farClip = clipping::far_m;
    }

    void update(const sim::State& jet, bool title, float elapsed) {
        using namespace loofah;
        namespace cam = ::engine::camera;
        const glm::vec3 up(0, 1, 0);
        const auto eye = jet.position - sim::forward(jet.heading, jet.climb) * chase_back + up * chase_up;
        auto chase = cam::look(eye, jet.position + up * chase_aim, lens);
        chase.sight = jet.position;
        cameras.offer(View::chase, chase, {.priority = 0, .name = "Chase"});
        if (title)
            cameras.offer(View::title, cam::look(jet.position + title_eye, jet.position + title_aim, lens),
                          {.priority = 1, .name = "Title"});
        cameras.step(elapsed);
    }
};
