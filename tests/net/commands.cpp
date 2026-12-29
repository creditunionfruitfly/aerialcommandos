#include "net/protocol/input.hpp"
#include <initializer_list>
#include <limits>

int main() {
    using net::protocol::valid;
    using F = std::numeric_limits<float>;
    if (!valid({}) || !valid({-1, 0, 1, 1, true})) return 1;
    for (float value : {F::quiet_NaN(), F::infinity(), -F::infinity(), -1.01f, 1.01f})
        if (valid({.pitch = value}) || valid({.roll = value}) || valid({.yaw = value}) || valid({.throttle = value}))
            return 1;
    return 0;
}
