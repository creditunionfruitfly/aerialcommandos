#pragma once
#include <glm/vec3.hpp>

namespace sim {
enum class Jet { tangent, pulpWagon, zephyrPeel };

namespace aero {
struct Air {
    double temperature, pressure, density, soundSpeed;
};

struct Airframe {
    double mass, area, span, chord;
    double xx, yy, zz, xz;
    double thrustScale, controlScale, rollRate;
    double weight() const;
    glm::dvec3 momentum(glm::dvec3 rates) const;
    glm::dvec3 acceleration(glm::dvec3 torque) const;
};

struct Surfaces {
    double elevator{}, aileron{}, rudder{};
};

struct Coefficients {
    double drag{}, side{}, lift{}, roll{}, pitch{}, yaw{};
};

struct Trim {
    double alpha{}, elevator{}, thrustRatio{};
    Coefficients coefficients;
};

Air air(double height);
const Airframe& airframe(Jet jet);
double dryThrust(const Airframe& jet, double density);
double thrustRatio(double lever);
double leverForRatio(double ratio);
double dragRise(double mach);

// The raw 45-term fit. Rates are body rates normalized by span (or chord)
// over twice airspeed. Deflections and aerodynamic angles are in radians.
Coefficients fit(double alpha, double beta, glm::dvec3 normalized, Surfaces controls);

// Control effectiveness and inverse for the same moment curve used in fit.
double elevatorFor(double alpha, double normalizedPitchRate, double moment);
Surfaces controlsFor(double alpha, double beta, glm::dvec3 normalized, glm::dvec3 moments, double controlScale);

// Clean, wings level flight with ground effect excluded to match the checks.
Trim trim(Jet jet, double speed, double height);
} // namespace aero
} // namespace sim
