#pragma once

#include "district.hpp"
#include "orlando_facts.hpp"
#include "central.hpp"
#include <span>
#include "scatter.hpp"
#include "tampa_facts.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <numbers>
#include <string_view>
#include <vector>

namespace world::urban {
namespace cityPlan = district;

enum class Tone { ivory, limestone, apricot, silver, bronze, sapphire, foam };
enum class Form { slab, ridge, column, step, crown, drum, terrace, block };
struct Lot {
    glm::vec2 center, size;
    float orientation, ground, height;
    Form form;
    Tone tone;
};
namespace bay {
#include "tampa_blocks.inc"
}
namespace inland {
#include "orlando_blocks.inc"
}

struct Building {
    Lot lot;
    glm::vec2 right, along;

    explicit Building(Lot site) : lot(site) {
        const auto angle = lot.orientation * (std::numbers::pi_v<float> / 180.f);
        right = {std::cos(angle), std::sin(angle)};
        along = {-right.y, right.x};
    }
    glm::vec3 at(glm::vec2 offset, float height) const {
        const auto p = lot.center + right * offset.x + along * offset.y;
        return {p.x, height, p.y};
    }
    float roof() const { return lot.ground + lot.height; }
    bool touches(const Building& other) const {
        const auto extent = [](const Building& b, glm::vec2 axis) {
            return .5f * (std::abs(glm::dot(axis, b.right))*b.lot.size.x +
                          std::abs(glm::dot(axis, b.along))*b.lot.size.y);
        };
        for (const auto axis : {right, along, other.right, other.along}) {
            if (std::abs(glm::dot(lot.center - other.lot.center, axis)) >=
                extent(*this, axis) + extent(other, axis) + cityPlan::alley_m) return false;
        }
        return true;
    }
};

struct Road {
    float width,x0,z0,x1,z1;
    glm::vec2 from() const { return {x0,z0}; }
    glm::vec2 to() const { return {x1,z1}; }
    float gap(glm::vec2 p) const {
        const auto along=to()-from();
        const auto relative=p-from();
        const float u=glm::clamp(glm::dot(relative,along)/glm::dot(along,along),0.f,1.f);
        return glm::length(relative-u*along)-width*.5f;
    }
};
#include "orlando_roads.inc"

struct Overpass {
    float x0,z0,x1,z1,width,level,ramp;
    int decks,house;
    constexpr Road approach() const { return {width,x0,z0,x1,z1}; }
};
inline constexpr Overpass crossings[] =
#include "river_spans.inc"
;
inline constexpr Road aisles[] =
#include "river_roads.inc"
;
inline constexpr auto arteries=[] {
    std::array<Road,std::size(aisles)+std::size(crossings)> roads{};
    std::size_t i=0;
    for (const auto& path : aisles) roads[i++]=path;
    for (const auto& deck : crossings) roads[i++]=deck.approach();
    return roads;
}();

// The high-rise silhouettes are hand placed. Fill the surrounding commercial
// grid only where marked, keeping an alley clear of every high-rise footprint.
struct Plan {
    std::span<const Lot> towers;
    std::span<const std::string_view> rows;
    float seed, street, west, north, ground, tallest;
    std::span<const Road> streets;
    std::span<const Lot> perimeter;
    glm::vec2 point(float east, float south) const {
        const auto axis = detail::circle(street*(std::numbers::pi_v<float>/180.f));
        return axis*east+glm::vec2(-axis.y,axis.x)*south;
    }
};

inline constexpr Plan bayPlan{bay::skyline,bay::streetPlan,district::seed,district::street_degrees,
                              district::west_m,district::north_m,district::base_m,tampa_facts::tallest_ft,arteries,bay::perimeter};
inline constexpr Plan lakePlan{inland::skyline,inland::streetPlan,central::seed,central::street_degrees,
                               central::west_m,central::north_m,central::base_m,orlando_facts::tallest_ft,traces,inland::perimeter};

inline std::vector<Building> blocks(const Plan& plan) {
    using namespace cityPlan;
    std::vector<Building> result;
    for (auto tower : plan.towers) {
        if (tower.height==0) tower.height=plan.tallest*foot_m;
        result.emplace_back(tower);
    }
    detail::Random random{std::uint32_t(plan.seed)};
    const auto select = [&](glm::vec3 v) { return v[int(random.unit() * 3)]; };
    float south = plan.north;
    for (auto row : plan.rows) {
        float east = plan.west;
        for (const char code : row) {
            const auto center = plan.point(east,south);
            east += block_width_m;
            if (code == '.') continue;
            const float h = select(code == 't' ? high_m : code == 'm' ? medium_m : low_m);
            const auto count = unsigned(Tone::foam) + 1;
            const auto tone = Tone(unsigned(random.unit() * float(count)));
            Building b({center, {select(midrise_width_m), select(midrise_depth_m)},
                        plan.street, plan.ground, h, Form::block, tone});
            float clearance=std::max(b.lot.size.x,b.lot.size.y)*.5f;
            for (const auto& road : plan.streets) clearance=std::min(clearance,road.gap(center));
            if (clearance<alley_m) continue;
            b.lot.size=glm::min(b.lot.size,glm::vec2(clearance*2));
            if (std::none_of(result.begin(), result.end(), [&](const Building& a) { return b.touches(a); }))
                result.push_back(b);
        }
        south += block_depth_m;
    }
    // The low outer masses are fitted between surveyed roads and the
    // existing blocks. Adding them last preserves each interior footprint.
    for (const auto& site : plan.perimeter) result.emplace_back(site);
    return result;
}

inline const std::vector<Building>& downtown() {
    static const auto sites = blocks(bayPlan);
    return sites;
}

inline const std::vector<Building>& lakefront() {
    static const auto sites = blocks(lakePlan);
    return sites;
}

enum class Skin { stone, ribbon, pane, copper, zinc };
struct Tier {
    const Building& building;
    float low, high;
    glm::vec2 foot, cap;
    Skin skin;

    int sides() const {
        switch (building.lot.form) {
        case Form::drum: return int(cityPlan::radial_segments);
        case Form::block:
        case Form::column:
        case Form::slab: return 4;
        default: return 8;
        }
    }
    glm::vec2 outline(int index) const {
        const auto count = sides();
        if (count == 4) {
            constexpr glm::vec2 corners[] = {{-1,-1}, {1,-1}, {1,1}, {-1,1}};
            return corners[index%4];
        }
        if (count == 8) {
            const float t = 1 - (building.lot.form == Form::step ? cityPlan::chamfer : cityPlan::bevel);
            const glm::vec2 corners[] = {{-t,-1}, {t,-1}, {1,-t}, {1,t}, {t,1}, {-t,1}, {-1,t}, {-1,-t}};
            return corners[index%8];
        }
        const float angle = 2 * std::numbers::pi_v<float> * float(index%count) / float(count);
        return {std::cos(angle), std::sin(angle)};
    }
    glm::vec3 corner(int index, bool upper) const {
        return building.at(outline(index) * (upper ? cap : foot), upper ? high : low);
    }
};

// The same sections and roof planes drive the far silhouette, close finish,
// and swept collisions. All offsets are local to the projected downtown pin.
template <class Emit>
void tiers(const Building& site, Emit emit) {
    using namespace cityPlan;
    const auto size = site.lot.size * .5f;
    const auto form = site.lot.form;
    const auto roof = site.roof();
    float previous = foundation_m;
    const auto slab = [&](float top, glm::vec2 half, Skin skin, glm::vec2 scale = {1, 1}) {
        emit(Tier{site, previous, top, half, half * scale, skin});
        previous = top;
    };
    if (form == Form::block) {
        const auto wall = site.lot.height > medium_m.y ? Skin::ribbon : Skin::pane;
        const auto tone = site.lot.tone;
        const bool setback = tone == Tone::apricot || tone == Tone::silver || tone == Tone::foam;
        auto upper = size;
        if (setback) {
            const float shoulder = setback_scale[int(unsigned(tone) % 3)];
            slab(site.lot.ground + site.lot.height * shoulder, size, wall);
            upper *= glm::vec2(terrace_scale, shoulder);
        }
        slab(roof - parapet_m, upper, wall);
        slab(roof, upper, Skin::stone);
        return;
    }
    slab(site.lot.ground + podium_height_m, size, Skin::stone);
    if (form == Form::ridge || form == Form::crown) {
        slab(roof - crown_m, size, Skin::pane);
        slab(roof - crown_m + coping_m, size, Skin::stone);
        const auto upper = form == Form::ridge ? glm::vec2(gable_width, gable_depth) : glm::vec2(gable_width);
        slab(roof, size, form == Form::ridge ? Skin::copper : Skin::zinc, upper);
    } else if (form == Form::step) {
        const float first = roof - glazed_penthouse_m - terrace_depth_m * terraces;
        slab(first, size, Skin::ribbon);
        auto width = size;
        for (int i = 1; i <= int(terraces); ++i) {
            width = size * std::lerp(1.f, terrace_scale, float(i) / terraces);
            slab(first + float(i)*terrace_depth_m, width, Skin::ribbon);
        }
        slab(roof, width * terrace_scale, Skin::pane);
    } else {
        const auto skin = form == Form::column || form == Form::drum ? Skin::pane : Skin::ribbon;
        const float height = form == Form::drum ? parapet_m : glazed_penthouse_m;
        slab(roof - height, size, skin);
        slab(roof - height + coping_m, size, Skin::stone);
        slab(roof, form == Form::drum ? size : size * terrace_scale, Skin::zinc);
    }
}
} // namespace world::urban
