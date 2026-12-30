#include "world/sea.hpp"
#include "world/sea-frame.hpp"
#include "world/foam.hpp"
#include "world/waves.hpp"
#include "world/regions.hpp"
#include "play_data.hpp"
#include "ground_detail.hpp"
#include "sea_review.hpp"
#include "sea_field.hpp"
#include "regional_samples.hpp"
#include "coasts.hpp"
#include "depths.hpp"
#include "sea_settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
// The game rounds a new floating origin to whole metres. A 3:4 heading
// crosses both axes of the wave period at a non-integer number of cycles.
glm::dvec2 previousOrigin(glm::dvec2 point) {
    return glm::round(point) - glm::round(glm::dvec2(.6, .8) * double(play_data::step_m));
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
        // Project a camera-relative point using separate double-precision
        // chart and origin terms, independently of palette's float path.
        const auto origin = previousOrigin(sample.offset);
        const auto center = (origin + glm::dvec2(region::sea_chart)) / double(region::sea_extent_m);
        const auto local = (glm::dvec2(sample.offset) - origin) / double(region::sea_extent_m);
        const auto uv = glm::clamp(center + local, 0., 1.) * 2. - 1.;
        const auto reframed = region::geoNorthWest({uv.x, -uv.y});
        check(glm::distance(glm::dvec2(p.northWest), reframed) < coasts::max_error_deg,
              "Water moved to different coordinates after a rebase");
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
// Independent phase oracle. Split the advancing fronts and the integer
// cycle counts between the floating origin and the mesh-local sample.
// Never recombine into absolute float metres before evaluating a phase.
glm::dvec3 localWave(glm::dvec2 origin, glm::dvec2 grid, glm::dvec2 rest, double time, double blend) {
    using namespace sea_field;
    const auto phase = [&](glm::dvec2 axis) {
        return glm::dot(origin, axis) + glm::dot(grid, axis) + glm::dot(rest, axis);
    };
    const auto front = [&](glm::vec3 v) {
        return std::sin(phase(glm::dvec2(v)) - time * v.z);
    };
    const auto x = front(front_east), z = front(front_south), wide = front(front_wide);
    const glm::dvec2 bend(x * bend_m.x + wide * bend_m.z, z * bend_m.y - wide * bend_m.z);
    const double gain = envelope.x + envelope.y * wide, cross = envelope.z * x * z;
    constexpr double turn = 2 * std::numbers::pi;
    glm::dvec3 result{};
    for (const auto& w : world::sea::table::waves) {
        const auto cycles = glm::round(glm::dvec2(w.east, w.south) * (double(w.k) * period_m / turn));
        const auto direction = glm::normalize(cycles);
        const double travelled = phase(cycles) + glm::dot(bend, cycles);
        const double angle = std::remainder(travelled, double(period_m)) * (turn / period_m) + w.phase;
        const auto orbital = [&](double omega) {
            const double a = angle - time * omega;
            const auto drift = direction * (w.q * std::cos(a));
            return glm::dvec3(drift.x, std::sin(a), drift.y);
        };
        const auto lake = orbital(w.slow) * double(w.lake), gulf = orbital(w.fast) * double(w.gulf);
        result += (lake + (gulf - lake) * blend) * (gain + (cycles.x > 0 ? cross : -cross));
    }
    return result;
}

void rebasing() {
    using namespace reference;
    const float step = sea_settings::anchor_step_m;
    double worst = 0;
    for (auto center : {fort.offset, skyway.offset, keys.offset, jacksonville.offset, panhandle.offset,
                        glm::vec2((sea_field::inner_m + sea_field::outer_m) * .5f, 0)}) {
        const auto grid = glm::round(center / step) * step;
        for (int i = 0; i < 256; ++i) {
            const glm::vec2 point = grid + glm::vec2(float(i % 16) + .125f, float(i / 16) - 7.875f);
            const double t = double(i) * 2.25;
            const auto blend = glm::smoothstep(double(sea_field::inner_m), double(sea_field::outer_m),
                                                glm::length(glm::dvec2(point)));
            const auto before = previousOrigin(point), after = glm::round(glm::dvec2(point));
            const glm::dvec2 first(grid), second(grid + glm::vec2(step, 0));
            const auto a = localWave(before, first - before, glm::dvec2(point) - first, t, blend);
            const auto b = localWave(after, second - after, glm::dvec2(point) - second, t, blend);
            check(glm::distance(a, b) < 1e-8, "Split phase changed at a moving origin");
            const auto cpu = glm::dvec3(world::sea::displacement(point, t));
            const double error = glm::distance(cpu, b);
            check(error < sea_review::rebase_error_m, "World and local wave phases diverged");
            worst = std::max(worst, error);
        }
    }
    std::cout << "Maximum wave displacement error across origin and grid shifts " << worst << " m\n";
}

void energy() {
    // Measure the actual moving field over four lattice cells per site.
    // Odd sample counts avoid the power-of-two carrier symmetries.
    const auto rms = [](glm::vec2 center, double expected) {
        constexpr int side = 97;
        double squares = 0;
        for (int frame = 0; frame < 4; ++frame)
            for (int z = -side / 2; z <= side / 2; ++z)
                for (int x = -side / 2; x <= side / 2; ++x) {
                    const auto p = center + glm::vec2(x, z) * (2 * sea_field::period_m / side);
                    const double y = world::sea::displacement(p, 29. * frame).y;
                    squares += y * y;
                }
        const double measured = std::sqrt(squares / (4 * side * side));
        check(std::abs(measured - expected) <= expected * sea_review::rms_fraction,
              "Wave energy outside the authored sea state");
        return measured;
    };
    const double lake = rms(reference::fort.offset, sea_review::lake_rms_m);
    const double gulf = rms(reference::skyway.offset, sea_review::gulf_rms_m);
    std::cout << "Measured RMS vertical offset, lake " << lake << " m, Gulf " << gulf << " m\n";
}

// Decode the same four values as the shader, using ties-to-even for its
// nearest-grid operation. C++ rounds half steps away from zero.
void framePacking() {
    using namespace world::sea;
    using namespace reference;
    const float step = sea_settings::anchor_step_m;
    const float top = sea_settings::displace_below_m;
    const auto anchor = [step](glm::vec4 p) {
        const glm::vec2 encoded(p.y, p.z);
        return glm::fract(p.w * 2.f) >= .5f ? encoded : glm::roundEven(encoded / step) * step;
    };
    double worst = 0;
    unsigned count = 0;
    for (const auto site : {fort.offset, skyway.offset, panhandle.offset, jacksonville.offset, keys.offset}) {
        const auto grid = glm::round(site / step) * step;
        for (const auto sign : {-1.f, 1.f}) {
            const auto tie = grid + glm::vec2(sign, -sign) * (.5f * step);
            for (const auto delta : {-.125f, -.0625f, -.03125f, 0.f, .03125f, .0625f, .125f}) {
                const auto point = tie + glm::vec2(delta, -delta);
                const auto desired = glm::round(point / step) * step;
                const auto previous = previousOrigin(point);
                const glm::dvec2 relative = glm::dvec2(point) - previous;
                const auto local = glm::vec2(relative - (glm::dvec2(desired) - previous));
                for (const auto altitude : {0.f, sea_field::level_m, (sea_field::level_m + top) * .5f,
                                            top - .01f, top, top * 2.f})
                    for (unsigned quality = 0; quality < 5; ++quality)
                        for (const bool wake : {false, true}) {
                            const glm::vec3 focus(point.x, altitude, point.y);
                            const double clock = 2713.625;
                            const auto [center, p] = frame(focus, clock, quality, wake);
                            check(center == desired && anchor(p) == desired, "Rounded water grid slipped");
                            check(frame(focus, clock, quality, wake).parameters == p && p.x == float(clock),
                                  "Paused Photo frame advanced the waves");
                            check(unsigned(p.w) == quality && (glm::fract(p.w) >= .5f) == wake,
                                  "Quality or wake flag lost");
                            const glm::vec2 stored(p.y, p.z);
                            const bool flat = glm::fract(2.f * p.w) >= .5f;
                            if (flat) check(stored == desired, "High-altitude water retained a false offset");
                            if (altitude >= top) check(flat, "High-altitude vertex work stayed active");
                            if (altitude <= sea_field::level_m) check(!flat, "Near-field waves skipped");
                            if (!flat) {
                                // Focus may lose one bit where the absolute grid is far
                                // from the Fort. Bound the resulting displacement error
                                // using the maximum derivative of smoothstep (3/2).
                                const auto error = glm::distance((stored - anchor(p)) * 2.f, local);
                                const double bound = 1.5 * sea_settings::max_displacement_m * error /
                                    (sea_field::level_m - sea_field::detail_m);
                                check(bound <= sea_review::rebase_error_m, "Camera focus lost on a grid shift");
                                worst = std::max(worst, bound);
                            }
                            ++count;
                        }
            }
        }
    }
    // Mixed models must keep land shader parameters, even when the lake
    // level, time and preset are updated repeatedly on the same object.
    namespace d = ground_detail;
    const glm::vec4 land(d::contrast, d::wet_taper_m, d::submerged, d::neutral);
    struct Material { int shader; glm::vec4 parameters; };
    Material park[] = {{int(d::shader_index),land}, {-1,{}}, {int(sea_settings::shader_slot),{}}};
    for (unsigned quality = 0; quality < 5; ++quality) {
        const double seconds = double(quality) * 13.75;
        lakeFrame(std::span<Material>(park), region::sea_eola, seconds, quality);
        const auto p = park[2].parameters;
        check(park[0].parameters == land && park[1].parameters == glm::vec4(0),
              "Lake update replaced the district ground material");
        check(anchor(p) == region::sea_eola && p.x == float(seconds) && p.w == float(quality) + .25f,
              "Elevated lake lost its clock, preset or pin");
    }
    std::cout << count << " water frames across signed half-steps, max displacement error bound " << worst << " m\n";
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
    rebasing();
    framePacking();
    energy();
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
