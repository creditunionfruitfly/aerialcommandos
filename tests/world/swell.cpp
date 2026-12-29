#include "world/sea.hpp"
#include "world/foam.hpp"
#include "world/waves.hpp"
#include "sea_field.hpp"
#include "regional_samples.hpp"
#include "coasts.hpp"
#include "depths.hpp"
#include "sea_settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/geometric.hpp>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
void colors() {
    using namespace world::sea;
    using namespace reference;
    const std::array samples{fort, skyway, southwest, southeast, keys, midWest, midEast, bend, transition,
                             eastLowerBoundary, eastUpperBoundary, westLowerBoundary, westUpperBoundary,
                             jacksonville, panhandle, eola};
    for (const auto& sample : samples) {
        const auto p = palette(sample.offset);
        check(glm::length(p.northWest - sample.degrees) < 2.f * coasts::max_error_deg, "Projection drift");
        check(p.coast >= 0.f && p.coast <= 1.f && p.brown >= 0.f && p.brown <= 1.f, "Palette overflow");
        check(p.water.absorption.r > p.water.absorption.g && p.water.absorption.r > p.water.absorption.b,
              "Red must attenuate first");
        const auto origin = glm::floor(sample.offset / sea_field::period_m) * sea_field::period_m;
        const auto restored = palette((sample.offset - origin) + origin);
        check(glm::distance(p.water.deep, restored.water.deep) < .00001f, "Rebase changed water color");
        // Test both sides of the transfer curve endpoints, independently of the terrain mask.
        for (auto step : {glm::vec2(1,0), glm::vec2(0,1)}) {
            const auto lo = palette(sample.offset - step), hi = palette(sample.offset + step);
            check(std::abs(hi.brown - lo.brown) < .0001f, "Palette seam at geographic boundary");
        }
    }
    for (const auto& site : {skyway, southwest, southeast, keys, midWest, midEast}) {
        const auto [nw, coast, brown, still, water] = palette(site.offset);
        check(coast > .99f && brown < .01f && still == 0.f && water.deep.b > water.deep.g &&
              water.shelf.g > water.shelf.r * 5.f, "Expected turquoise coastal water");
        check(water.reflection.b > water.reflection.r, "Turquoise reflection lost");
    }
    for (const auto& site : {panhandle, jacksonville}) {
        const auto [nw, coast, brown, still, water] = palette(site.offset);
        check(coast > .99f && brown > .99f && still == 0.f && water.deep.r > water.deep.g &&
              water.deep.g > water.deep.b && water.reflection.r > water.reflection.b, "Expected brown north");
    }
    check(std::abs(palette(transition.offset).brown - .5f) < .001f, "Expected halfway transition");
    check(palette(fort.offset).coast == 0.f && palette(eola.offset).coast == 0.f, "Inland water leaked into ocean");
    check(palette(fort.offset).water.absorption.g > .3f, "Lake lost its tannins");
    const glm::vec2 pool(coasts::spring.x, coasts::spring.z);
    check(palette(pool).water.absorption.g < .1f, "Spring lost its clarity");
    check(height(pool, 3.2) == 0.f && height(eola.offset, 19.7) == 0.f, "Calm plane displaced");
    std::cout << samples.size() << " coastal, inland and transition palette checks\n";
}
void foam() {
    using world::sea::Foam;
    Foam field;
    const auto side = unsigned(coasts::wake_pixels);
    const auto stride = side * 4;
    const auto pixel = coasts::wake_width_m / float(side);
    const glm::vec2 origin(-184680, -71040);
    const glm::vec3 center(origin.x + pixel * .5f, 0, origin.y + pixel * .5f);
    std::vector<std::uint8_t> gpu(std::size_t(side) * stride);
    const auto paint = [&](Foam::Update rect) {
        const auto [x, y, width, height] = rect;
        check(x + width <= side && y + height <= side && width && height, "Wake upload exceeded bounds");
        const auto src = field.source(rect);
        const std::size_t pitch = std::size_t(src.strideTexels) * 4;
        check(src.strideTexels == side, "Wake pitch must be in texels");
        check(src.bytes.size() >= pitch * (height - 1) + width * 4, "Wake would read past its last row");
        for (unsigned row = 0; row < height; ++row) {
            const auto index = (y + row) * stride + x * 4;
            std::copy_n(src.bytes.begin() + row * pitch, width * 4, gpu.begin() + index);
        }
    };
    const auto draw = [&](glm::vec2 anchor) {
        const auto updates = field.draw(anchor);
        for (const auto rect : updates) paint(rect);
        check(field.pixels().empty() || std::ranges::equal(field.pixels(), gpu), "Wake upload missed changed texels");
        return updates.size();
    };
    const auto intensity = [&](unsigned channel) {
        unsigned maximum = 0;
        for (std::size_t i = channel; i < gpu.size(); i += 4)
            maximum = std::max(maximum, unsigned(gpu[i]));
        return maximum;
    };
    check(draw(origin) == 0, "Empty sea uploaded pixels");
    field.impact({center, 112, true});
    check(draw(origin) && intensity(2) == 255 && !intensity(1), "Orange did not leave pulp");
    // Owner's 29 Dec 2026 duck run. The old byte pitch made this merged
    // strip ask for 5,226,752 bytes with only 4,192,512 available.
    constexpr Foam::Update ducks{448, 0, 64, 320};
    const auto observed = field.source(ducks);
    check(observed.bytes.size() == 4'192'512, "Unexpected starting byte in the duck capture");
    check(((ducks.height - 1) * stride + ducks.width) * 4 == 5'226'752, "Wrong failing rectangle");
    paint(ducks);
    paint({side - 1, side - 1, 1, 1});
    paint({0, 0, side, side});
    check(std::ranges::equal(field.pixels(), gpu), "Dirty rectangle upload scrambled the foam");
    const auto first = gpu;
    const auto shift = unsigned(sea_settings::anchor_step_m / pixel) * 4;
    draw(origin + glm::vec2(sea_settings::anchor_step_m, 0));
    check(std::equal(gpu.begin(), gpu.end() - shift, first.begin() + shift), "Camera snap moved foam in world space");
    field.step(5);
    draw(origin);
    check(intensity(2) > 100 && intensity(2) < 130, "Pulp fade midpoint");
    field.step(9.9);
    draw(origin);
    check(intensity(2) > 0, "Pulp disappeared before ten seconds");
    field.step(10);
    check(draw(origin) && !intensity(2) && !field.active(), "Pulp survived ten seconds");
    check(!draw(origin), "Static water has recurring transfer cost");

    field.impact({center, 45, false});
    field.wake(center, {0, 0, -16}, 28);
    draw(origin);
    check(intensity(0) && intensity(1) && !intensity(2), "White spray or bow wake missing");
    const auto farSide = origin + glm::vec2(coasts::wake_width_m, 0);
    check(draw(farSide) && !intensity(0) && !intensity(1), "Trails wrapped across the field");
    for (int i = 1; i < 181; ++i) {
        field.step(10. + double(i) / 60.);
        field.wake(center + glm::vec3(0, 0, -16.f * float(i) / 60.f), {0, 0, -16}, 28);
    }
    check(field.active() == 1, "One vessel consumed multiple wake slots");
    check(draw(origin) && intensity(0) && !intensity(1), "Wake should remain after thinning spray");
    field.step(0);
    check(draw(origin) && !field.active() && !intensity(0), "Checkpoint retained old wake");
    std::cout << "Splash lifetime, wake upload bounds, camera shifts and resets verified\n";
}
} // namespace

int main() {
    colors();
    foam();
    using namespace world::sea;
    const float period = sea_field::period_m;
    float totalSteepness = 0;
    for (const auto& w : table::waves) {
        const float turns = w.k * period / (2 * std::numbers::pi_v<float>);
        for (float d : {w.east, w.south})
            check(std::abs(turns*d - std::round(turns*d)) < .001f, "Unstable wave phase lattice");
        // Compare generated float angular frequencies with an independent
        // double evaluation that reads depth from each source JSON directly.
        const auto dispersion = [&](double d, double omega) {
            const double expected = double(sea_field::gravity) * double(w.k) * std::tanh(double(w.k) * d);
            check(std::abs(omega * omega - expected) <= expected * 1e-6, "Finite-depth dispersion mismatch");
        };
        dispersion(sea_depth::lake, w.slow);
        dispersion(sea_depth::gulf, w.fast);
        totalSteepness += w.k * w.q * std::max(w.gulf, w.lake);
    }
    check(totalSteepness < 1, "Wave profile folds over");
    float lake = 0, ocean = 0, change = 0;
    for (int i = 0; i < 720; ++i) {
        const double time = double(i) / 12;
        const auto shore = glm::vec2(8,-4);
        const auto far = glm::vec2(-184684,-71070);
        for (const auto rest : std::array{shore, far, glm::vec2(18000,0)}) {
            const auto moved = displacement(rest, time);
            check(glm::length(moved) < sea_settings::max_displacement_m, "Wave escaped material bounds");
            const auto p = rest + glm::vec2(moved.x, moved.z);
            check(std::abs(height(p, time) - moved.y) < .008f, "Floating body differs from wave height");
            if (rest == shore) lake += moved.y * moved.y;
            if (rest == far) ocean += moved.y * moved.y;
        }
        const auto before = displacement(far, time);
        const glm::vec2 origin = glm::floor(far/period)*period;
        const auto local = far - origin;
        check(glm::distance(before, displacement(origin + local, time)) < .0001f,
              "Rebasing a location changed a wave");
        // Neighbouring cells share a carrier but not the advancing wave sets.
        const auto other = displacement(far + glm::vec2(period,-period), time);
        change += (before.y-other.y)*(before.y-other.y);
        for(const glm::vec2 edge : {glm::vec2(0,period*8),glm::vec2(-period*8,0)}) {
            const glm::vec2 gap(.002f);
            check(glm::distance(displacement(edge-gap,time),displacement(edge+gap,time)) < .005f,
                  "Visible seam across a carrier wrap");
        }
    }
    check(change>ocean*.25f, "Adjacent carrier cells have a repeated pattern");
    check(ocean > lake && lake > 0, "Gulf and lake lost distinct sea states");
    std::cout << std::size(table::waves) << " pairs, 720 wave samples per site\n";
}
