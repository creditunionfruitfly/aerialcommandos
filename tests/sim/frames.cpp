#include "sim/frames.hpp"
#include <array>
#include <cstdio>
#include <numbers>

int main() {
    using namespace sim::frames;
    constexpr double halfPi = std::numbers::pi / 2;
    constexpr glm::dvec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
    bool ok = true;
    const auto check = [&](glm::dvec3 value, glm::dvec3 expect, const char* name) {
        if (!(glm::length(value - expect) < 1e-10)) {
            std::fprintf(stderr, "%s: %.5f %.5f %.5f\n", name, value.x, value.y, value.z);
            ok = false;
        }
    };
    check(toWorld(north, x), -z, "forward");
    check(toWorld(north, y), x, "right");
    check(toWorld(north, z), -y, "down");
    check(toWorld(attitude(halfPi, 0, 0), x), x, "heading");
    check(toWorld(attitude(0, halfPi, 0), x), y, "pitch");
    check(toWorld(attitude(0, 0, halfPi), y), -y, "bank");
    check(toWorld(rotate(north, y, halfPi), x), y, "body rate");
    for (const auto& e : std::array{glm::dvec3{.4, -.8, 1.2}, glm::dvec3{-2.1, 1.3, -2.8}}) {
        const auto q = attitude(e.x, e.y, e.z);
        const auto a = angles(q);
        check({a.heading, a.pitch, a.bank}, e, "orientation");
        check(toBody(q, toWorld(q, e)), e, "round trip");
    }
    return ok ? 0 : 1;
}
