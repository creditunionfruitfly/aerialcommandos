#include "input.hpp"
#include <cmath>

namespace net::protocol {
bool valid(const sim::Input& input) {
    const auto axis = [](float value) { return std::isfinite(value) && std::abs(value) <= 1.f; };
    return axis(input.pitch) && axis(input.roll) && axis(input.yaw) && axis(input.throttle) &&
           input.trim >= -1 && input.trim <= 1 && input.flaps >= -1 && input.flaps <= 1;
}
} // namespace net::protocol
