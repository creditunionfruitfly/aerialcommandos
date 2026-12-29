#include "florida.hpp"
#include "airfield.hpp"
#include "bath.hpp"
#include "coasts.hpp"
#include "detail.hpp"
#include "runway.hpp"
#include "bayside.hpp"
#include "shoretrees.hpp"
#include "bridge_layout.hpp"
#include "district.hpp"
#include "park.hpp"
#include "central.hpp"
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
    shade_ = stage.spawn(stage.load(detail::vegetation(tampa::shadeTrees()), "Causeway trees"));
    const auto urban = glm::translate(glm::mat4(1), tampa::city());
    harbor_ = stage.spawn(stage.load(detail::waterfront(), "River district"), urban);
    boulevard_ = stage.spawn(stage.load(detail::vegetation(tampa::river::gardens()), "Riverfront trees"), urban);
    towers_ = stage.spawn(stage.load(detail::downtown(), "Downtown Tampa"), urban);
    roofs_ = stage.spawn(stage.load(detail::rooftops(), "Roof fittings"), urban);
    park_ = stage.spawn(stage.load(detail::eolaPark(), "Lake Eola"));
    grove_ = stage.spawn(stage.load(detail::vegetation(eola::trees()), "Park canopy"));
    lakefront_ = stage.spawn(stage.load(detail::lakefront(), "Lakefront towers"));
    lakefrontRoofs_ = stage.spawn(stage.load(detail::lakefrontRoofs(), "Lakefront details"));
    for (const auto object : {bridge_, fittings_, shade_, harbor_, boulevard_, towers_, roofs_, bath_, garden_, park_, grove_,
                              lakefront_, lakefrontRoofs_})
        (void)stage.show(object, false);
    parkVisible_ = groveVisible_ = quartersVisible_ = rooflineVisible_ = false;
    spanVisible_ = fittingsVisible_ = shadeVisible_ = false;
    harborVisible_ = boulevardVisible_ = towersVisible_ = roofsVisible_ = false;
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
    show(tampa::groveCenter(), bridge_layout::hysteresis_m, shade_, shadeVisible_, bay_grove::distance_m);
    show(tampa::city(), river_grid::hysteresis_m, harbor_, harborVisible_, river_grid::visible_m);
    show(tampa::city(), river_grid::hysteresis_m, boulevard_, boulevardVisible_, river_grid::detail_m);
    show(tampa::city(), district::hysteresis_m, towers_, towersVisible_, district::distance_m);
    show(tampa::city(), district::hysteresis_m, roofs_, roofsVisible_, district::detail_m);
    show(coasts::spring, bath::hysteresis_m, bath_, bathVisible_, bath::visible_m);
    show(coasts::spring, bath::hysteresis_m, garden_, gardenVisible_, bath::handwork_m);
    show(eola::center,eola_site::hysteresis_m,park_,parkVisible_,eola_site::visible_m);
    show(eola::center,eola_site::hysteresis_m,grove_,groveVisible_,eola_site::detail_m);
    show(eola::reference,central::hysteresis_m,lakefront_,quartersVisible_,central::visible_m);
    show(eola::reference,central::hysteresis_m,lakefrontRoofs_,rooflineVisible_,central::detail_m);
    if (parkVisible_) {
        // The local water vertices already sit at the surveyed level. Keep
        // the regional material in absolute coordinates without swell.
        (void)stage.parameters(park_,glm::vec4(float(matchSeconds),eola::pin,float(quality)+.25f));
    }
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
