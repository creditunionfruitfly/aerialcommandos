#include "florida.hpp"
#include "airfield.hpp"
#include "bath.hpp"
#include "coasts.hpp"
#include "detail.hpp"
#include "runway.hpp"
#include "tampa.hpp"
#include "bridge_layout.hpp"
#include "district.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace world {
void Florida::load(engine::stage::Stage& stage, const std::filesystem::path& content) {
    ground_.load(stage, content);
    water_.load(stage);
    island_ = stage.spawn(stage.load(detail::island(), "Fort Loofah"));
    buildings_ = stage.spawn(stage.load(detail::buildings(), "Hangars and tower"));
    vegetation_ = stage.spawn(stage.load(detail::vegetation(), "Palms and reeds"));
    bath_ = stage.spawn(stage.load(detail::bathhouse(), "Sheltered spring"));
    garden_ = stage.spawn(stage.load(detail::garden(), "Spring garden"));
    steam_.load(stage);
    bathVisible_ = gardenVisible_ = false;
    const auto center = glm::translate(glm::mat4(1), tampa::bridge());
    bridge_ = stage.spawn(stage.load(detail::bridge(), "Skyway"), center);
    fittings_ = stage.spawn(stage.load(detail::bridgeFinish(), "Road furniture"), center);
    const auto urban = glm::translate(glm::mat4(1), tampa::city());
    towers_ = stage.spawn(stage.load(detail::downtown(), "Downtown Tampa"), urban);
    roofs_ = stage.spawn(stage.load(detail::rooftops(), "Roof fittings"), urban);
    for (const auto object : {bridge_, fittings_, towers_, roofs_, bath_, garden_}) (void)stage.show(object, false);
    spanVisible_ = fittingsVisible_ = towersVisible_ = roofsVisible_ = false;
    origin_ = {};
    baseVisible_ = nearVisible_ = true;
}

void Florida::place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin,
                    double matchSeconds, unsigned quality) {
    ground_.place(stage, position, origin);
    water_.place(stage, position, origin, matchSeconds, quality);
    const auto show = [&](glm::vec3 at, float margin, auto object, bool& visible, float radius) {
        const auto next = glm::distance(position, at) < radius + (visible ? margin : 0.f);
        if (next && (!visible || origin != origin_))
            (void)stage.move(object, glm::translate(glm::mat4(1), at - origin), engine::stage::Motion::teleport);
        if (next != visible) (void)stage.show(object, next);
        visible = next;
    };
    show(tampa::bridge(), bridge_layout::hysteresis_m, bridge_, spanVisible_, bridge_layout::distance_m);
    show(tampa::bridge(), bridge_layout::hysteresis_m, fittings_, fittingsVisible_, bridge_layout::detail_m);
    show(tampa::city(), district::hysteresis_m, towers_, towersVisible_, district::distance_m);
    show(tampa::city(), district::hysteresis_m, roofs_, roofsVisible_, district::detail_m);
    show(coasts::spring, bath::hysteresis_m, bath_, bathVisible_, bath::visible_m);
    show(coasts::spring, bath::hysteresis_m, garden_, gardenVisible_, bath::handwork_m);
    steam_.place(stage,position,origin,matchSeconds);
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
