#include "sea.hpp"
#include "sea_field.hpp"
#include "waves.hpp"

#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace world::sea {
glm::vec3 displacement(glm::vec2 rest, double seconds) {
    const float blend = glm::smoothstep(sea_field::inner_m, sea_field::outer_m, glm::length(rest));
    const auto p = glm::fract(rest / sea_field::period_m) * sea_field::period_m;
    glm::vec3 result(0);
    for (const auto& wave : table::waves) {
        const float phase = wave.k * (p.x * wave.east + p.y * wave.south) + wave.phase;
        const auto sample = [&](float a, float omega) {
            const float t = phase - omega * float(seconds);
            const float offset = wave.q * a * std::cos(t);
            return glm::vec3(offset * wave.east, a * std::sin(t), offset * wave.south);
        };
        if (blend == 0.f) result += sample(wave.lake, wave.slow);
        else if (blend == 1.f) result += sample(wave.gulf, wave.fast);
        else result += glm::mix(sample(wave.lake, wave.slow), sample(wave.gulf, wave.fast), blend);
    }
    return result;
}

float height(glm::vec2 at, double seconds) {
    auto rest = at;
    for (int i = 0; i < int(sea_field::iterations); ++i) {
        const auto moved = displacement(rest, seconds);
        rest = at - glm::vec2(moved.x, moved.z);
    }
    return displacement(rest, seconds).y;
}
} // namespace world::sea
