#include "florida.hpp"
#include "airfield.hpp"
#include "bath.hpp"
#include "coasts.hpp"
#include "detail.hpp"
#include "runway.hpp"
#include "bayside.hpp"
#include "shoretrees.hpp"
#include "bridge_layout.hpp"
#include "stay_fan.hpp"
#include "district.hpp"
#include "park.hpp"
#include "sea-frame.hpp"
#include "central.hpp"
#include "wood_detail.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace world {
void Florida::load(engine::stage::Stage& stage, const std::filesystem::path& content) {
    ground_.load(stage, content);
    water_.load(stage);
    island_ = stage.spawn(stage.load(detail::island(), "Fort Loofah"));
    buildings_ = stage.spawn(stage.load(detail::buildings(), "Hangars and tower"));
    const auto plant = [&](detail::Planting trees, std::string name, glm::vec3 at = glm::vec3(0)) {
        const auto transform = glm::translate(glm::mat4(1),at);
        const auto canopy = stage.spawn(stage.load(std::move(trees.canopy),name+" canopy"),transform);
        const auto foliage = stage.spawn(stage.load(std::move(trees.foliage),std::move(name)),transform);
        (void)stage.show(canopy,false);
        (void)stage.show(foliage,false);
        return Woodland{canopy,foliage};
    };
    airfield_ = plant(detail::vegetation(),"Palms and reeds");
    bath_ = stage.spawn(stage.load(detail::bathhouse(), "Sheltered spring"));
    garden_ = stage.spawn(stage.load(detail::garden(), "Spring garden"));
    steam_.load(stage);
    bathVisible_ = gardenVisible_ = false;
    const auto center = glm::translate(glm::mat4(1), tampa::bridge());
    bridge_ = stage.spawn(stage.load(detail::bridge(&cableDraw_), "Skyway"), center);
    stayCover_ = stage.spawn(stage.load(detail::stayCover(), "Distant stays"), center);
    fittings_ = stage.spawn(stage.load(detail::bridgeFinish(), "Road furniture"), center);
    causeway_ = plant(detail::vegetation(tampa::shadeTrees()),"Causeway trees",tampa::groveCenter());
    const auto urban = glm::translate(glm::mat4(1), tampa::city());
    harbor_ = stage.spawn(stage.load(detail::waterfront(), "River district"), urban);
    boulevard_ = plant(detail::vegetation(tampa::river::gardens()),"Riverfront trees",tampa::city());
    towers_ = stage.spawn(stage.load(detail::downtown(), "Downtown Tampa"), urban);
    roofs_ = stage.spawn(stage.load(detail::rooftops(), "Roof fittings"), urban);
    parkModel_ = stage.load(detail::eolaPark(), "Lake Eola");
    park_ = stage.spawn(parkModel_);
    grove_ = plant(detail::vegetation(eola::trees()),"Park trees",eola::center);
    lakefront_ = stage.spawn(stage.load(detail::lakefront(), "Lakefront towers"));
    lakefrontRoofs_ = stage.spawn(stage.load(detail::lakefrontRoofs(), "Lakefront details"));
    for (const auto object : {bridge_, stayCover_, fittings_, harbor_, towers_, roofs_, bath_, garden_, park_,
                              lakefront_, lakefrontRoofs_})
        (void)stage.show(object, false);
    parkVisible_ = quartersVisible_ = rooflineVisible_ = false;
    spanVisible_ = fittingsVisible_ = filtering_ = false;
    harborVisible_ = towersVisible_ = roofsVisible_ = false;
    origin_ = glm::vec3(0.f);
    baseVisible_ = true;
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
    const auto forest = [&](Woodland& trees, glm::vec3 at, float margin, float radius) {
        show(at,margin,trees.canopy,trees.crownVisible,wood_detail::crown_range_m);
        show(at,margin,trees.foliage,trees.leavesVisible,radius);
    };
    forest(airfield_,glm::vec3(0),airfield::hide_offset_m,airfield::distance_detail_m);
    forest(causeway_,tampa::groveCenter(),bridge_layout::hysteresis_m,bay_grove::distance_m);
    forest(boulevard_,tampa::city(),river_grid::hysteresis_m,river_grid::detail_m);
    forest(grove_,eola::center,eola_site::hysteresis_m,eola_site::detail_m);
    show(tampa::bridge(), bridge_layout::hysteresis_m, bridge_, spanVisible_, bridge_layout::distance_m);
    const auto filter=spanVisible_ && tampa::fan::filtered(position-tampa::bridge(),filtering_);
    if (filter && (!filtering_ || origin!=origin_))
        (void)stage.move(stayCover_,glm::translate(glm::mat4(1),tampa::bridge()-origin),
                         engine::stage::Motion::teleport);
    if (filter!=filtering_) {
        (void)stage.show(bridge_,cableDraw_,!filter);
        (void)stage.show(stayCover_,filter);
        filtering_=filter;
    }
    show(tampa::bridge(), bridge_layout::hysteresis_m, fittings_, fittingsVisible_, bridge_layout::detail_m);
    show(tampa::city(), river_grid::hysteresis_m, harbor_, harborVisible_, river_grid::visible_m);
    show(tampa::city(), district::hysteresis_m, towers_, towersVisible_, district::distance_m);
    show(tampa::city(), district::hysteresis_m, roofs_, roofsVisible_, district::detail_m);
    show(coasts::spring, bath::hysteresis_m, bath_, bathVisible_, bath::visible_m);
    show(coasts::spring, bath::hysteresis_m, garden_, gardenVisible_, bath::handwork_m);
    show(eola::center,eola_site::hysteresis_m,park_,parkVisible_,eola_site::visible_m);
    show(eola::reference,central::hysteresis_m,lakefront_,quartersVisible_,central::visible_m);
    show(eola::reference,central::hysteresis_m,lakefrontRoofs_,rooflineVisible_,central::detail_m);
    if (parkVisible_) sea::lakeFrame(stage.materials(parkModel_), eola::pin, matchSeconds, quality);
    steam_.place(stage,position,origin,matchSeconds);
    if (origin != origin_) {
        const auto shift = glm::translate(glm::mat4(1), -origin);
        for (const auto object : {island_, buildings_})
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
}
} // namespace world
