#include "world/sea.hpp"
#include "world/waves.hpp"
#include "sea_field.hpp"
#include "depths.hpp"
#include "sea_settings.hpp"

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
} // namespace

int main() {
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
    float lake = 0, ocean = 0;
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
        const auto after = displacement(far + glm::vec2(period,-period), time);
        check(glm::distance(before, after) < .0001f, "Origin shift changed a wave");
    }
    check(ocean > lake && lake > 0, "Gulf and lake lost distinct sea states");
    std::cout << std::size(table::waves) << " pairs, 720 wave samples per site\n";
}
