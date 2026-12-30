#include "encounter.hpp"
#include "campaign.hpp"
#include "fruit.hpp"
#include "physics.hpp"
#include "ai_pilot.hpp"
#include "air_data.hpp"
#include "flares_data.hpp"
#include "guns_data.hpp"
#include "juice_data.hpp"
#include "missile_data.hpp"
#include "skyway.hpp"
#include "orange_data.hpp"
#include "orange_stock.hpp"
#include "sortie_data.hpp"
#include "tide_data.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim {
Stock loadout(Jet jet) {
    const float oranges = jet == Jet::pulpWagon ? orange_stock::pulp_wagon :
                          jet == Jet::zephyrPeel ? orange_stock::zephyr_peel : orange_stock::tangent;
    return {int(missile_data::carried), int(oranges), int(flares_data::carried)};
}

// Fly left of Juice Box. The jet's heading keeps this point on the same
// side after passing abeam, when the bearing to the blimp swings aft.
glm::vec3 serviceLane(glm::vec3 tanker, float heading) {
    const glm::vec3 right{std::cos(heading), 0, std::sin(heading)};
    return tanker - right * juice_data::rearm_lane_m;
}
} // namespace sim

namespace sim::play {
namespace {
namespace gun = guns_data;
namespace msl = missile_data;
namespace fuel = juice_data;
namespace peel = flares_data;
constexpr float rad = std::numbers::pi_v<float> / 180;
constexpr int gunDelay = ticks(1 / gun::rounds_per_s);
constexpr int lockTime = ticks(msl::lock_s);
constexpr int hoseTime = ticks(fuel::rearm_s);
static_assert(gunDelay > 0 && lockTime > 0 && hoseTime > 0);

bool selectable(const Encounter& f, int i) {
    if (i < 0 || i >= count(f.vessels)) return false;
    const auto& v = slot(f.vessels, i);
    return v.active && !v.flat && !v.hidden;
}

int nextTarget(const Encounter& f) {
    const int n = count(f.vessels);
    for (int i = 1; i <= n; ++i) {
        const int index = (f.hud.target + i) % n;
        if (selectable(f, index)) return index;
    }
    return -1;
}

void lock(Encounter& f, const State& player, bool cycle, const Environment& world) {
    auto& hud = f.hud;
    auto& stock = f.stock;
    const int old = hud.target;
    if (cycle || !selectable(f, old)) hud.target = nextTarget(f);
    if (hud.target != old) stock.lockTicks = 0;
    hud.hasLead = false;
    hud.distance = 0;
    hud.chamber = -1;
    hud.obstructed = false;
    bool inside = false;
    if (hud.target >= 0) {
        const auto& v = slot(f.vessels, hud.target);
        hud.aim = v.position;
        for (int i = 0; i < v.chambers; ++i) {
            const auto& part = slot(v.hull, i);
            if (part.marked && part.pressure > 0) {
                hud.aim = center(v, part);
                hud.chamber = i;
                break;
            }
        }
        const auto to = hud.aim - player.position;
        hud.distance = glm::length(to);
        hud.lead = fruit::lead(player, hud.aim, v.velocity);
        hud.hasLead = (f.mission != campaign::swans || outbound::patrol(f)) && f.mission != campaign::barges &&
                      glm::length(hud.lead - player.position) <= gun::muzzle_mps * gun::lifetime_s;
        inside = hud.distance > 0 && hud.distance <= msl::range_m &&
                 glm::dot(forward(player.heading, player.pitch), to) >= std::cos(msl::cone_deg * rad) * hud.distance;
        if (f.mission == campaign::barges) inside = false;
        if (inside && f.mission == campaign::swans && world.obstacle) {
            const auto origin = runway::center - world.runwayCenter;
            hud.obstructed = world.obstacle(player.position + origin, hud.aim + origin, sortie_data::aim_clearance_m);
            inside = !hud.obstructed;
        }
    }
    if (!inside) stock.lockTicks = 0;
    else if (stock.lockTicks < lockTime && ++stock.lockTicks == lockTime)
        emit(f, Cue::lock, hud.aim, hud.target);
    stock.lock = static_cast<float>(stock.lockTicks) / lockTime;
}

void trigger(Encounter& f, const State& player, const CombatInput& in) {
    auto& stock = f.stock;
    const auto fire = [&](Shot kind, glm::vec3 velocity, int target = -1) {
        return spawn(f, kind, player.position, velocity, target);
    };
    if (stock.gunWait > 0) --stock.gunWait;
    if (!in.guns || stock.overheated || (f.mission == campaign::swans && !outbound::patrol(f)) ||
        f.mission == campaign::barges) {
        const float delay = stock.overheated ? gun::steam_s : gun::cool_s;
        stock.heatUnits = std::max(0.f, stock.heatUnits - gun::burst_rounds * tick / delay);
        stock.heat = stock.heatUnits / gun::burst_rounds;
        if (stock.heat <= gun::resume_heat) stock.overheated = false;
    } else if (stock.gunWait == 0) {
        const int i = fire(Shot::carrot, fruit::launch(player, f.hud));
        if (i >= 0) {
            ++stock.rounds;
            stock.gunWait = gunDelay;
            slot(f.shots, i).glow = stock.rounds % static_cast<int>(gun::glow_every) == 0;
            emit(f, Cue::shot, player.position, i);
            stock.heatUnits = std::min(gun::burst_rounds, stock.heatUnits + 1);
            stock.heat = stock.heatUnits / gun::burst_rounds;
            if (stock.heat >= 1) {
                stock.overheated = true;
                emit(f, Cue::steam, player.position);
            }
        }
    }
    if (in.missile && stock.missiles > 0 && stock.lockTicks == lockTime) {
        const int i = fire(Shot::missile, forward(player.heading, player.pitch) * msl::speed_mps, f.hud.target);
        if (i >= 0) {
            slot(f.shots, i).release = {player.jet, loadout(player.jet).oranges + stock.missiles};
            --stock.missiles;
            stock.lockTicks = 0;
            stock.lock = 0;
            f.hud.ride = i;
            emit(f, Cue::firedMissile, player.position, i);
        }
    }
    if (in.orange && stock.oranges > 0) {
        const int i = fire(Shot::orange, player.velocity);
        if (i >= 0) {
            slot(f.shots, i).release = {player.jet, stock.oranges};
            --stock.oranges;
            emit(f, Cue::droppedOrange, player.position, i);
        }
    }
    if (in.flares && stock.flares > 0) {
        auto velocity = player.velocity * peel::speed_fraction;
        velocity.y -= peel::fall_mps;
        const int i = fire(Shot::peel, velocity);
        if (i >= 0) {
            --stock.flares;
            emit(f, Cue::peel, player.position, i);
        }
    }
}

void steer(Encounter& f, Projectile& shot, const State& player) {
    const float speed = shot.enemy ? msl::incoming_speed_mps : msl::speed_mps;
    const float turn = shot.enemy ? msl::incoming_turn_dps : msl::turn_dps;
    if (shot.decoy < 0) {
        for (int i = 0; i < count(f.shots); ++i) {
            const auto& lure = slot(f.shots, i);
            if (lure.active && lure.kind == Shot::peel && lure.enemy != shot.enemy &&
                glm::length(shot.position - lure.position) <= peel::draw_radius_m) {
                shot.decoy = i;
                break;
            }
        }
    }
    glm::vec3 at{}, motion{};
    if (shot.decoy >= 0) {
        const auto& lure = slot(f.shots, shot.decoy);
        if (!lure.active || lure.kind != Shot::peel || lure.enemy == shot.enemy) {
            shot.active = false;
            return;
        }
        at = lure.position;
        motion = lure.velocity;
    } else if (shot.enemy) {
        at = player.position;
        motion = player.velocity;
    } else if (selectable(f, shot.target)) {
        const auto& v = slot(f.vessels, shot.target);
        at = v.position;
        for (int i = 0; i < v.chambers; ++i) {
            const auto& ch = slot(v.hull, i);
            if (ch.marked && ch.pressure > 0) { at = center(v, ch); break; }
        }
        motion = v.velocity;
    } else return;
    const auto next = at + motion * std::min(msl::look_ahead_s, glm::length(at - shot.position) / speed);
    shot.velocity = fruit::bend(glm::normalize(shot.velocity), next - shot.position, rad * turn * tick) * speed;
}

void advance(Encounter& f, Projectile& shot, State& player, const Environment& world, const Terrain& terrain) {
    const auto start = shot.position;
    float reach = 0, life = 0;
    switch (shot.kind) {
    case Shot::carrot:
        reach = gun::radius_m;
        life = gun::lifetime_s;
        shot.position += shot.velocity * tick;
        shot.position.y -= .5f * air_data::gravity_mps2 * tick * tick;
        shot.velocity.y -= air_data::gravity_mps2 * tick;
        break;
    case Shot::orange:
        reach = orange_data::diameter_m / 2;
        life = orange_data::max_fall_s;
        fruit::fall(shot.position, shot.velocity, world.wind, tick);
        break;
    case Shot::missile:
        reach = msl::radius_m;
        life = msl::give_up_s;
        steer(f, shot, player);
        if (!shot.active) return;
        shot.position += shot.velocity * tick;
        break;
    case Shot::peel:
        life = peel::life_s;
        shot.position += shot.velocity * tick;
        shot.velocity.y -= air_data::gravity_mps2 * tick;
        break;
    case Shot::juice:
        life = fuel::lifetime_s;
        shot.position += shot.velocity * tick;
        break;
    }
    // A round fired on the very last metre of the range cannot spill out.
    const auto origin = runway::center - world.runwayCenter;
    if (f.mission == campaign::barges) {
        const auto delta = shot.position + origin - campaign::plan(campaign::precision).anchor;
        if (std::hypot(delta.x,delta.z) <= skyway::quiet_radius_m) {
            shot.active = false;
            return;
        }
    }
    if ((f.sparring || f.campaign) && campaign::margin(f,shot.position + origin) < 0) {
        shot.active = false;
        return;
    }
    // Real scenery cannot be hit or used as a target. Dissolve a missile
    // quietly if a building comes between the jet and a moving swan.
    if ((f.mission == campaign::swans || f.mission == campaign::barges) && world.obstacle &&
        world.obstacle(start + origin, shot.position + origin, reach)) {
        shot.active = false;
        return;
    }
    ++shot.ticks;
    shot.age = static_cast<float>(shot.ticks) * tick;
    if (shot.decoy >= 0) {
        const auto& lure = slot(f.shots, shot.decoy);
        if (crosses(start - lure.position, shot.position - lure.position, fuel::hit_radius_m))
            shot.active = false;
    } else if (shot.kind != Shot::peel) {
        if (shot.enemy) {
            const auto previous = player.position - player.velocity * tick;
            if (!player.bailed && crosses(start - previous, shot.position - player.position, fuel::hit_radius_m)) {
                damage(f, player, shot.kind);
                shot.active = false;
            }
        } else if (hit(f, shot.kind, start, shot.position, reach)) shot.active = false;
    }
    if (shot.active && shot.position.y <= fruit::surface(shot.position, world, terrain)) {
        shot.active = false;
        if (f.mission == campaign::barges && shot.kind == Shot::orange) {
            (void)hit(f, shot.kind, start, shot.position, tide_data::burst_m);
        }
        if (f.mission < campaign::swans || shot.position.y <= 0)
            emit(f, Cue::splash, shot.position, static_cast<int>(shot.kind), std::abs(shot.velocity.y));
    }
    if (shot.ticks >= ticks(life)) shot.active = false;
}

} // namespace

void service(Encounter& f, State& player) {
    auto& stock = f.stock;
    player.canopy = std::max(0.f, player.canopy - tick / fuel::canopy_s);
    player.intake = std::max(0.f, player.intake - tick / fuel::intake_s);
    player.flapJam = std::max(0.f, player.flapJam - tick / fuel::flap_s);
    const auto delta = f.juiceBox - player.position;
    const bool near = f.tanker && !player.bailed && !player.grounded &&
                      glm::length(delta) <= fuel::rearm_distance_m && std::abs(delta.y) <= fuel::rearm_height_m;
    if (!near) stock.rearmTicks = 0;
    else if (stock.rearmTicks < hoseTime && ++stock.rearmTicks == hoseTime) {
        supply(f, player.jet);
        stock.rearmTicks = hoseTime;
        player.juice = player.canopy = player.intake = player.flapJam = 0;
        emit(f, Cue::rearmed, player.position);
    }
    stock.rearm = static_cast<float>(stock.rearmTicks) / hoseTime;
}
int spawn(Encounter& f, Shot kind, glm::vec3 position, glm::vec3 velocity, int target, bool enemy) {
    for (int i = 0; i < count(f.shots); ++i) {
        auto& shot = slot(f.shots, i);
        if (shot.active) continue;
        shot = {.active = true, .enemy = enemy, .kind = kind, .position = position,
                .velocity = velocity, .target = target};
        if ((f.sparring || outbound::patrol(f)) && !enemy && kind != Shot::peel)
            f.provoked = ticks(ai_pilot::active_duration_s);
        return i;
    }
    return -1;
}

void supply(Encounter& f, Jet jet) {
    f.stock = loadout(jet);
    campaign::equip(f);
}

void damage(Encounter& f, State& player, Shot cause) {
    if (player.bailed) return;
    f.clean = false;
    f.sinceHit = 0;
    ++f.impacts;
    player.canopy = 1;
    const float amount = cause == Shot::missile ? fuel::missile_juice : fuel::hit_juice;
    player.juice = std::min(1.f, player.juice + amount);
    if (f.impacts % 3 == 2) player.intake = 1;
    if (f.impacts % 3 == 0) player.flapJam = 1;
    emit(f, Cue::hit, player.position, static_cast<int>(cause));
    if (player.juice >= 1) {
        physics::release(player);
        emit(f, Cue::juiced, player.position);
    }
}

void fire(Encounter& f, State& player, const CombatInput& input,
          const Environment& world, const Terrain& terrain) {
    service(f, player);
    const bool wasChased = f.hud.incoming;
    f.hud.incoming = false;
    for (int i = 0; i < count(f.shots); ++i) {
        auto& shot = slot(f.shots, i);
        if (!shot.active) continue;
        advance(f, shot, player, world, terrain);
        if (!shot.active && i == f.hud.ride) f.hud.ride = -1;
        if (shot.active && shot.enemy && shot.kind == Shot::missile && shot.decoy < 0) f.hud.incoming = true;
    }
    if (!wasChased && f.hud.incoming) emit(f, Cue::incoming, player.position);
    f.hud.hasImpact = false;
    if (player.grounded || player.bailed) {
        f.stock.lock = 0;
        f.stock.lockTicks = 0;
        f.hud.hasLead = false;
        return;
    }
    lock(f, player, input.lock, world);
    trigger(f, player, input);
    if (f.stock.oranges > 0) {
        const auto mark = fruit::preview(player.position, player.velocity, world, terrain);
        f.hud.hasImpact = mark.valid;
        f.hud.impact = mark.position;
        f.hud.impactSeconds = mark.seconds;
    }
}
} // namespace sim::play
