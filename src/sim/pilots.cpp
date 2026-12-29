#include "encounter.hpp"
#include "fruit.hpp"
#include "ai_mellow.hpp"
#include "ai_pilot.hpp"
#include "ai_regular.hpp"
#include "ai_tangy.hpp"
#include "ai_training.hpp"
#include "ai_weights.hpp"
#include "flares_data.hpp"
#include "juice_data.hpp"
#include "missile_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::play {
namespace {
namespace a = ai_pilot;
namespace training = ai_training;
namespace w = ai_weights;
constexpr float tau = 2 * std::numbers::pi_v<float>;
constexpr float rad = tau / 360;

struct Skill {
    float reaction, aim;
};

Skill tuning(Difficulty difficulty) {
    if (difficulty == Difficulty::mellow) return {ai_mellow::reaction_s, ai_mellow::aim_deg};
    if (difficulty == Difficulty::tangy) return {ai_tangy::reaction_s, ai_tangy::aim_deg};
    return {ai_regular::reaction_s, ai_regular::aim_deg};
}

bool chased(const Encounter& f, int index) {
    return std::any_of(f.shots.begin(), f.shots.end(), [index](const auto& shot) {
        return shot.active && !shot.enemy && shot.kind == Shot::missile &&
               shot.target == index && shot.decoy < 0;
    });
}

Maneuver choose(const Encounter& f, const Vessel& v, const State& player, bool evading, float phase) {
    const float distance = glm::length(player.position - v.position);
    const bool awake = f.provoked > 0 && !player.bailed && !player.grounded;
    Maneuver best = Maneuver::patrol;
    float score = w::patrol;
    const auto consider = [&](Maneuver option, float weight, bool possible) {
        if (possible && weight > score) { best = option; score = weight; }
    };
    consider(Maneuver::intercept, w::intercept * a::intercept_score, awake && distance <= a::intercept_m);
    consider(Maneuver::showingOff, w::showing_off * a::show_score,
             awake && distance > a::show_m && std::fmod(phase, a::show_period_s) < a::show_s);
    consider(Maneuver::bombingRun, w::bombing_run * a::bombing_score,
             awake && distance < a::drop_m && v.position.y - player.position.y > a::dive_margin_m);
    consider(Maneuver::evade, w::evade * a::evade_score, evading || (awake && distance < a::evade_m));
    return best;
}

Input toward(const State& pilot, glm::vec3 point) {
    const auto delta = point - pilot.position;
    const float heading = std::atan2(delta.x, -delta.z);
    const float turn = std::remainder(heading - pilot.heading, tau) / (rad * a::turn_error_deg);
    const float climb = std::atan2(delta.y, a::altitude_lookahead_m) / (rad * a::climb_error_deg);
    return {.pitch = std::clamp(climb, -a::max_climb_input, a::max_climb_input),
            .roll = std::clamp(turn, -1.f, 1.f)};
}

Input steer(const Pilot& pilot, const Vessel& v, const State& player, float phase) {
    const float side = v.pilot % 2 == 0 ? 1.f : -1.f;
    switch (pilot.maneuver) {
    case Maneuver::patrol: {
        const float angle = tau * phase / a::patrol_period_s;
        auto marker = v.anchor + glm::vec3{std::sin(angle), 0, std::cos(angle)} * a::patrol_radius_m;
        marker.y = a::patrol_height_m;
        return toward(pilot.flight, marker);
    }
    case Maneuver::intercept: {
        auto mark = player.position;
        mark.y = std::max(mark.y, a::clearance_m);
        return toward(pilot.flight, mark);
    }
    case Maneuver::bombingRun: {
        auto mark = player.position;
        mark.y += a::dive_margin_m;
        return toward(pilot.flight, mark);
    }
    case Maneuver::evade: return {.pitch = a::evade_pull, .roll = side * a::evade_turn};
    case Maneuver::showingOff: return {.pitch = a::show_pull, .roll = side * a::show_turn};
    }
    return {};
}

bool obstacle(const State& pilot, const Environment& world, const Terrain& terrain) {
    const auto offset = runway::center - world.runwayCenter;
    const auto here = pilot.position;
    const auto ahead = here + pilot.velocity * a::terrain_lookahead_s;
    if (here.y < fruit::surface(here, world, terrain) + a::clearance_m ||
        ahead.y < fruit::surface(ahead, world, terrain) + a::clearance_m) return true;
    return terrain.blocked && terrain.blocked(here + offset, ahead + offset, training::drone_radius_m);
}

void toss(Encounter& f, glm::vec3 origin, const State& player, float error, bool missile) {
    const auto relative = player.position - origin;
    const float speed = missile ? missile_data::incoming_speed_mps : juice_data::glob_mps;
    const auto point = relative + player.velocity * (glm::length(relative) / speed);
    const float phase = static_cast<float>(f.ticks) * tick * tau / a::aim_sway_s;
    const float heading = std::atan2(point.x, -point.z) + std::cos(phase) * error * rad;
    const float rise = std::atan2(point.y, std::hypot(point.x, point.z)) + std::sin(phase) * error * rad;
    spawn(f, missile ? Shot::missile : Shot::juice, origin, forward(heading, rise) * speed, -1, true);
}

void think(Encounter& f, const State& player, int index, Skill skill) {
    auto& v = slot(f.vessels, index);
    auto& pilot = slot(f.pilots, v.pilot);
    const float clock = static_cast<float>(f.ticks) * tick;
    const float phase = clock + static_cast<float>(v.pilot) * a::patrol_period_s / pool_sizes::pilots;
    const bool incoming = chased(f, index);
    pilot.maneuver = choose(f, v, player, incoming, phase);
    pilot.input = steer(pilot, v, player, phase);
    pilot.think = ticks(skill.reaction);
    if (incoming && pilot.flares > 0) {
        auto trail = v.velocity * flares_data::speed_fraction;
        trail.y -= flares_data::fall_mps;
        if (spawn(f, Shot::peel, v.position, trail, -1, true) >= 0) --pilot.flares;
    }
    if (pilot.shoot > 0 || (pilot.maneuver != Maneuver::intercept &&
                            pilot.maneuver != Maneuver::bombingRun)) return;
    const auto to = player.position - v.position;
    const auto nose = forward(v.heading, v.pitch);
    const float distance = glm::length(to);
    const bool overhead = pilot.maneuver == Maneuver::bombingRun;
    if (distance > a::shot_distance_m ||
        (!overhead && glm::dot(to, nose) < distance * std::cos(a::shot_cone_deg * rad))) return;
    const bool missile = !overhead && ++pilot.salvos % static_cast<int>(a::salvo_period) == 0;
    toss(f, v.position, player, skill.aim, missile);
    pilot.shoot = ticks(a::shot_interval_s);
}
} // namespace

void populate(Encounter& f) {
    f.vessels[0] = inflatable(Kind::pith, training::sentry, training::sentry_radius_m);
    f.vessels[1] = inflatable(Kind::peelboat, training::skiff, training::skiff_radius_m);
    f.vessels[2] = inflatable(Kind::barge, training::barge, training::barge_radius_m);
    static_assert(pool_sizes::pilots + 3 <= pool_sizes::vessels);
    for (int i = 0; i < count(f.pilots); ++i) {
        auto& p = slot(f.pilots, i);
        const auto at = training::leader + training::spacing * static_cast<float>(i - count(f.pilots) / 2);
        p.flight = airStart(Mode::easy, at, training::heading_deg * rad);
        p.flares = static_cast<int>(flares_data::carried);
        auto& v = slot(f.vessels, 3 + i);
        v = inflatable(Kind::rindcraft, at, training::drone_radius_m);
        v.pilot = i;
        v.heading = p.flight.heading;
        v.velocity = p.flight.velocity;
    }
}

void pilots(Encounter& f, const State& player, const Environment& world, const Terrain& terrain) {
    if (f.provoked > 0) --f.provoked;
    const auto skill = tuning(f.difficulty);
    for (int i = 0; i < count(f.vessels); ++i) {
        auto& v = slot(f.vessels, i);
        if (!v.active || v.flat) continue;
        if (v.kind == Kind::pith) {
            if (v.cooldown > 0) --v.cooldown;
            if (f.provoked > 0 && !player.grounded && !player.bailed && v.cooldown == 0 &&
                glm::length(player.position - v.position) < training::sentry_range_m) {
                toss(f, v.position, player, skill.aim, false);
                v.cooldown = ticks(training::sentry_reload_s);
            }
        }
        if (v.pilot < 0) continue;
        auto& pilot = slot(f.pilots, v.pilot);
        if (pilot.shoot > 0) --pilot.shoot;
        if (--pilot.think <= 0) think(f, player, i, skill);
        auto controls = pilot.input;
        if (obstacle(pilot.flight, world, terrain)) {
            controls.pitch = a::clearance_pull;
            controls.roll = (v.pilot % 2 == 0 ? 1.f : -1.f) * a::clearance_turn;
        }
        auto air = world;
        air.ground = fruit::surface(v.position, world, terrain);
        step(pilot.flight, controls, air);
        v.position = pilot.flight.position;
        v.velocity = pilot.flight.velocity;
        v.heading = pilot.flight.heading;
        v.pitch = pilot.flight.pitch;
        v.bank = pilot.flight.bank;
    }
}
} // namespace sim::play
