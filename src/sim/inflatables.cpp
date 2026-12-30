#include "encounter.hpp"
#include "campaign.hpp"
#include "frames.hpp"
#include "fruit.hpp"
#include "ai_training.hpp"
#include "duck_data.hpp"
#include "pressure_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim {
glm::vec3 center(const Vessel& vessel, const Chamber& chamber) {
    const auto frame = frames::attitude(vessel.heading, vessel.pitch, vessel.bank);
    const auto body = frames::toBody(frames::north, chamber.offset);
    return vessel.position + glm::vec3(frames::toWorld(frame, body));
}

float radius(const Chamber& chamber) {
    return chamber.radius * std::lerp(pressure_data::min_scale, 1.f, chamber.pressure);
}

namespace play {
namespace {
namespace p = pressure_data;
namespace training = ai_training;
constexpr float tau = 2 * std::numbers::pi_v<float>;

void escape(Encounter& f, const Vessel& v) {
    // Crew leave in their own pool. Nothing in this pool is targetable.
    const bool flying = v.kind == Kind::pith || v.kind == Kind::rindcraft;
    for (int seat = 0; seat < v.chambers; ++seat) {
        const auto point = center(v, slot(v.hull, seat));
        const float drift = seat % 2 ? -p::crew_drift_mps : p::crew_drift_mps;
        for (int i = 0; i < count(f.crew); ++i) {
            auto& pilot = slot(f.crew, i);
            if (pilot.active) continue;
            pilot = {true, flying, point, {drift, flying ? -p::umbrella_mps : 0, 0}};
            emit(f, Cue::crew, point, i);
            break;
        }
    }
}

void pressure(Encounter& f, Vessel& v, int index) {
    bool taut = false;
    for (int i = 0; i < v.chambers; ++i) {
        auto& chamber = slot(v.hull, i);
        chamber.pressure = std::max(0.f, chamber.pressure - chamber.leak * tick);
        if (chamber.pressure <= p::flat_threshold) chamber.pressure = 0;
        if (chamber.marked && chamber.pressure > 0) taut = true;
    }
    if (v.kind == Kind::duck) {
        // A training duck has a single connected air bladder.
        for (auto& part : v.hull) part.pressure = v.hull.front().pressure;
    }
    if (taut) return;
    v.flat = true;
    ++f.popped;
    f.score += static_cast<int>(p::points_per_pop);
    emit(f, Cue::pop, v.position, index);
    if (v.hidden && !f.secret) {
        // Wet Feet also accepts a free-aim carrot hit. Its normal pop and
        // score remain intact, and the recorder sees the same discovery.
        f.secret = true;
        if (f.campaign) emit(f, Cue::medal, v.position, 4);
    }
    if (v.kind != Kind::duck) escape(f, v);
}

void animate(Vessel& v, float time) {
    const auto previous = v.position;
    if (v.kind == Kind::duck) {
        const float phase = v.hidden ? std::numbers::pi_v<float> : 0;
        v.position.y = v.anchor.y + duck_data::bob_m * std::sin(tau * time / duck_data::bob_period_s + phase);
        if (v.path != 0) {
            const float wiggle = duck_data::parade_width_m * std::sin(tau * time / duck_data::parade_period_s);
            if (v.path == 1) v.position.x = v.anchor.x + wiggle;
            if (v.path == 2) v.position.x = v.anchor.x - wiggle;
        }
    } else if (v.pilot < 0) {
        const float speed = v.kind == Kind::pith ? training::sentry_speed_mps :
                            v.kind == Kind::peelboat ? training::skiff_speed_mps : training::barge_speed_mps;
        const float phase = time * speed / training::circle_radius_m;
        v.position = v.anchor + glm::vec3{std::sin(phase) * training::circle_radius_m,
                                         training::bob_m * std::sin(phase),
                                         (std::cos(phase) - 1) * training::circle_radius_m};
        v.heading = tau / 4 - phase;
    }
    if (v.pilot < 0) v.velocity = (v.position - previous) / tick;
}

// Earliest time along a relative segment, including a fruit already inside
// at the start of a tick. Choose the nearest chamber, independent of order.
float entry(glm::vec3 start, glm::vec3 end, float reach) {
    constexpr float miss = 2;
    const glm::vec3 step = end - start;
    const float c = glm::dot(start, start) - reach * reach;
    if (c <= 0) return 0;
    const float a = glm::dot(step, step);
    const float b = glm::dot(start, step);
    const float discriminant = b * b - a * c;
    if (a == 0 || b >= 0 || discriminant < 0) return miss;
    return c / (-b + std::sqrt(discriminant));
}
} // namespace

Vessel inflatable(Kind kind, glm::vec3 position, float size, bool hidden) {
    Vessel v;
    v.kind = kind;
    v.active = true;
    v.hidden = hidden;
    v.anchor = v.position = position;
    v.hull[0] = {.radius = size, .marked = true};
    v.chambers = 1;
    if (kind == Kind::duck) {
        const float scale = size / duck_data::body_m;
        v.chambers = 3;
        v.heading = duck_data::facing_deg * tau / 360;
        v.hull[1] = {duck_data::head * scale, duck_data::head_m * scale};
        v.hull[2] = {duck_data::tail * scale, duck_data::tail_m * scale};
    } else if (kind == Kind::bigPeel) {
        v.chambers = 3;
        v.hull[1] = v.hull[2] = v.hull[0];
        v.hull[0].offset.z = -2 * size * p::chamber_spacing;
        v.hull[2].offset.z = -v.hull[0].offset.z;
    } else if (kind == Kind::pith || kind == Kind::barge) {
        v.chambers = 2;
        v.hull[0].offset.z = -size * p::chamber_spacing;
        v.hull[1] = v.hull[0];
        v.hull[1].offset.z *= -1;
    }
    return v;
}

void inflatables(Encounter& f, const Environment& world, const Terrain& terrain) {
    const float elapsed = static_cast<float>(f.ticks) * tick;
    for (int i = 0; i < count(f.vessels); ++i) {
        auto& v = slot(f.vessels, i);
        if (!v.active) continue;
        if (v.flat) {
            v.fold = std::min(1.f, v.fold + tick / p::fold_s);
            if (v.fold == 1) v.active = false;
        } else {
            const auto y = v.position.y;
            if (f.mission >= campaign::swans && v.kind != Kind::duck)
                campaign::patrol(f, v, i);
            else animate(v, v.kind == Kind::duck ? static_cast<float>(f.beatTicks) * tick : elapsed);
            if (terrain.wave && (v.kind == Kind::barge || v.kind == Kind::peelboat || v.kind == Kind::bigPeel)) {
                // The same absolute wave function drives the hull, hit chambers and rendered surface.
                const auto absolute = v.position + runway::center - world.runwayCenter;
                const glm::vec2 at(absolute.x, absolute.z);
                const auto wave = [&](glm::vec2 point) { return terrain.wave(point, double(f.ticks) * tick); };
                const float span = v.hull[0].radius;
                const float c = std::cos(v.heading), s = std::sin(v.heading);
                const glm::vec2 bow = glm::vec2(s, -c) * span, right = glm::vec2(c, s) * span;
                v.position.y = v.anchor.y + wave(at);
                v.pitch = std::atan2(wave(at + bow) - wave(at - bow), span * 2);
                v.bank = std::atan2(wave(at - right) - wave(at + right), span * 2);
                v.velocity.y = (v.position.y - y) / tick;
            }
            pressure(f, v, i);
        }
    }
    for (auto& pilot : f.crew) {
        if (!pilot.active) continue;
        pilot.seconds += tick;
        pilot.position += pilot.velocity * tick;
        const float water = fruit::surface(pilot.position, world, terrain);
        if (!pilot.umbrella || pilot.position.y <= water) {
            pilot.position.y = water;
            pilot.velocity = world.wind;
            pilot.umbrella = false;
        }
        if (pilot.seconds >= p::crew_flight_s) {
            emit(f, Cue::rescue, pilot.position);
            pilot.active = false;
        }
    }
}

bool crosses(glm::vec3 start, glm::vec3 end, float reach) {
    return entry(start, end, reach) <= 1;
}

bool hit(Encounter& f, Shot kind, glm::vec3 from, glm::vec3 to, float reach) {
    int index = -1, section = -1;
    float earliest = 2;
    for (int i = 0; i < count(f.vessels); ++i) {
        auto& v = slot(f.vessels, i);
        if (!v.active || v.flat) continue;
        if (f.mission >= campaign::swans && v.hidden) continue;
        for (int n = 0; n < v.chambers; ++n) {
            const auto& part = slot(v.hull, n);
            if (part.pressure <= p::flat_threshold) continue;
            const glm::vec3 at = center(v, part);
            const float where = entry(from - (at - v.velocity * tick), to - at, reach + radius(part));
            if (where <= 1 && where < earliest) {
                earliest = where;
                index = i;
                section = n;
            }
        }
    }
    if (index < 0) return false;
    auto& vessel = slot(f.vessels, index);
    auto& part = slot(vessel.hull, vessel.kind == Kind::duck ? 0 : section);
    const bool intact = part.leak == 0;
    const float dent = kind == Shot::orange ? p::orange_dent :
                       kind == Shot::missile ? p::missile_dent : p::carrot_dent;
    const float leak = kind == Shot::orange ? p::orange_leak_s :
                       kind == Shot::missile ? p::missile_leak_s : p::carrot_leak_s;
    part.pressure = std::max(0.f, part.pressure - dent);
    part.leak += leak;
    if (f.mission == campaign::barges && vessel.kind == Kind::barge && kind == Shot::orange) {
        // A jumbo tears through both halves of the same deck. A second
        // barge still needs a separate, aimed drop.
        for (int cell = 0; cell < vessel.chambers; ++cell) slot(vessel.hull, cell).leak = part.leak;
    }
    ++f.hits;
    f.score += static_cast<int>(p::points_per_hit);
    const auto where = glm::mix(from, to, earliest);
    emit(f, Cue::puncture, where, index);
    if (intact) emit(f, Cue::leak, where, index);
    return true;
}
} // namespace play
} // namespace sim
