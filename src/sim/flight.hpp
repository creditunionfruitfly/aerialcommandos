#pragma once
#include "aero.hpp"
#include "easy.hpp"
#include "runway.hpp"
#include <cstdint>
#include <glm/gtc/quaternion.hpp>

namespace sim {
inline constexpr float tick = 1.f / easy::tick_hz;
enum class Mode { easy, sim };

struct Input {
    float pitch{}, roll{}, yaw{}, throttle{}; // Positive pulls up, banks right, turns right and adds power.
    bool brakes{};                          // Held.
    bool gear{};                            // Pressed edges from here down.
    int flaps{}, trim{};                    // -1, 0 or +1. Positive lowers flaps or raises the nose.
    bool reset{}, land{};                   // Tap R for centered trim. Easy can request an approach.
    bool operator==(const Input&) const = default;
};

struct Environment {
    float ground{};                         // Ground or water height at the aircraft, in local metres.
    glm::vec3 wind{0.f};                       // Air mass velocity in world axes, metres per second.
    glm::vec3 runwayCenter = runway::center; // Subtract the same floating origin as State::position.
    bool (*obstacle)(glm::vec3 start, glm::vec3 end, float radius){}; // Scenery only, in absolute coordinates.
    bool noBail{};                          // Protected scenery. No combat or ejections.
};

struct Dynamics {
    glm::dquat attitude{1, 0, 0, 0};
    glm::dvec3 rates{0.}, velocity{0.}, remainder{0.}, stick{0.};
    double gearTarget{}, flapTarget{}, power{}, recovery{};
    double guard{}, escape{};               // Clearance assist time remaining and target flight path.
    bool ready{}, departing{}, clearing{};
    bool operator==(const Dynamics&) const = default;
};

struct State {
    glm::vec3 position{0, easy::start_height_m, 0}; // East, height, south in metres.
    float speed = easy::cruise_mps;                // True airspeed in metres per second.
    float heading{}, climb{}, bank{};              // Nose clockwise from north, path up, right wing down.
    float throttle = easy::cruise_throttle;
    std::uint64_t ticks{};
    std::uint64_t discontinuities{};               // Forced pose or velocity resets, retained between ticks.
    Mode mode{Mode::easy};
    Jet jet{Jet::tangent};
    glm::vec3 velocity{0, 0, -easy::cruise_mps};   // World velocity, including wind.
    float pitch{}, alpha{}, beta{};                 // Nose attitude, attack and sideslip. All angles in radians.
    float load{1}, mach{}, highGSeconds{};
    float gear{}, flaps{}, trim{};                  // Gear and flaps 0..1, trim in requested g above neutral.
    float elevator{}, aileron{}, rudder{}, airbrake{}; // Physical deflections in radians, brake 0..1.
    float juice{}, canopy{}, intake{}, flapJam{};  // Juice and temporary impairments, each 0..1.
    bool grounded{}, landed{}, landing{}, stall{}, bailed{};
    bool bounced{}, liftedOff{};                    // Single-tick events.
    Dynamics body{};                                // Integrated state, retained verbatim by a checkpoint.
    bool operator==(const State&) const = default;
};

State airStart(Mode mode, glm::vec3 position, float heading = 0, float speed = easy::cruise_mps,
               Jet jet = Jet::tangent);
State onRunway(Mode mode = Mode::easy, Jet jet = Jet::tangent);
State approach(Mode mode = Mode::easy, Jet jet = Jet::tangent);
void step(State& flight, const Input& input, const Environment& world = {});
State interpolate(const State& previous, const State& current, float fraction);
glm::vec3 forward(float heading, float climb);
} // namespace sim
