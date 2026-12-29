#include "florida.hpp"
#include "airfield.hpp"
#include "detail.hpp"
#include "runway.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace world {
void Florida::load(engine::stage::Stage& stage, const std::filesystem::path& content) {
    ground_.load(stage, content);
    water_.load(stage);
    island_ = stage.spawn(stage.load(detail::island(), "Fort Loofah"));
    buildings_ = stage.spawn(stage.load(detail::buildings(), "Hangars and tower"));
    vegetation_ = stage.spawn(stage.load(detail::vegetation(), "Palms and reeds"));
    origin_ = {};
    baseVisible_ = nearVisible_ = true;
}

void Florida::place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin,
                    double matchSeconds, unsigned quality) {
    ground_.place(stage, position, origin);
    water_.place(stage, position, origin, matchSeconds, quality);
    if (origin != origin_) {
        const auto shift = glm::translate(glm::mat4(1), -origin);
        for (const auto object : {island_, buildings_, vegetation_})
            (void)stage.move(object, shift, engine::stage::Motion::teleport);
        origin_ = origin;
    }
    const float distance = glm::distance(position, runway::center);
    const auto visible = [distance](bool current, float radius) {
        return distance < radius + (current ? airfield::hide_offset_m : 0.f);
    };
    if (visible(baseVisible_, airfield::distance_airfield_m) != baseVisible_) {
        baseVisible_ = !baseVisible_;
        (void)stage.show(island_, baseVisible_);
        (void)stage.show(buildings_, baseVisible_);
    }
    if (visible(nearVisible_, airfield::distance_detail_m) != nearVisible_) {
        nearVisible_ = !nearVisible_;
        (void)stage.show(vegetation_, nearVisible_);
    }
}
} // namespace world
