#include "render/daylight.hpp"

#include <cmath>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
} // namespace

int main() {
    using namespace daylight_sky;
    const auto& training = departure(1);
    check(&departure(0) == &training && &departure(-1) == &training && &departure(6) == &training,
          "Practice and unknown missions must use the training sky");
    check(departure(1).hour_utc < departure(3).hour_utc && departure(3).hour_utc < departure(5).hour_utc &&
          departure(5).hour_utc < departure(4).hour_utc && departure(4).hour_utc < departure(2).hour_utc,
          "Act one should run morning, noon, afternoon, golden hour, dusk in local time order");
    for (int mission = 1; mission <= 5; ++mission) {
        const auto& d = departure(mission);
        check(d.visibility_m > d.haze_height_m && d.haze_height_m > 0 && d.base_m > d.haze_height_m,
              "Mist should thin below the low cloud deck");
        check(d.manual_gain > 0 && d.cover > 0 && d.cover < 1 && d.depth_m > 0, "Invalid sky recipe");
        for (const auto& pin : world::points()) {
            const glm::vec3 eye(world::local(pin.point, world::fort(), 3000));
            const auto shift = glm::vec3(std::round(eye.x), 0, std::round(eye.z));
            for (bool low : {false, true}) {
                const auto begin = at(eye, {}, 0, mission, low);
                const auto fly = at(eye, {}, 987.125, mission, low);
                const auto pause = at(eye - shift, shift, 987.125, mission, low);
                check(&begin.air == &d && &begin.cloud == (low ? &training : &d), "Wrong weather at launch");
                check(begin.hour == d.hour_utc && fly.hour > begin.hour, "Clock did not advance");
                check(pause.hour == fly.hour && pause.site.latitude == fly.site.latitude &&
                      pause.site.longitude == fly.site.longitude, "Sun moved with the origin");
                check(std::abs(pause.driftX + shift.x - fly.driftX) < 1e-9 &&
                      std::abs(pause.driftZ + shift.z - fly.driftZ) < 1e-9, "Cloud deck moved with the origin");
            }
        }
    }
}
