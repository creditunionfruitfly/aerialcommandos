#pragma once

#include "crossing.hpp"
#include "fishing.hpp"

namespace world::tampa {
// Work in the main span frame so the public paths, deck and shore meet
// consistently through origin changes. Only the bay side widens at overlooks.
struct Landing {
    Section frame;
    float width;
    float fromBank;
    float pile(float side) const { return side * (.5f * width - fishing::pile_inset_m); }
};

inline std::vector<Landing> boardwalk(std::span<const vec2> survey) {
    namespace f = fishing;
    std::vector<Landing> result;
    const float first = survey.front().x, last = survey.back().x;
    const auto bays = unsigned(std::ceil((last - first) / f::bay_m));
    for (unsigned i = 0; i <= bays; ++i) {
        const float s = std::lerp(first, last, float(i)/float(bays));
        const float fromBank = s < 0 ? s - first : last - s;
        const float level = std::lerp(causeway::crown_m, f::level_m, glm::smoothstep(0.f, f::ramp_m, fromBank));
        auto frame = surveyed(s, level, survey);
        float extra = 0;
        for (const auto& bay : traces::overlooks) {
            const float outside = std::max(bay.x-s, s-bay.y);
            if (outside < f::bay_m) extra = std::max(extra, bay.z * (1 - glm::smoothstep(0.f, f::bay_m, outside)));
        }
        frame.at += frame.right * (.5f * extra);
        result.push_back({frame, f::width_m + extra, fromBank});
    }
    return result;
}

inline const std::array<std::vector<Landing>, 2>& boardwalks() {
    static const std::array paths{boardwalk(traces::north), boardwalk(traces::south)};
    return paths;
}
} // namespace world::tampa
