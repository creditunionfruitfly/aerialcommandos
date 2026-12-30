#include "campaign.hpp"
#include "encounter.hpp"
#include "ai_mellow.hpp"
#include "ai_regular.hpp"
#include "ai_tangy.hpp"
#include "bridge_layout.hpp"
#include "bridge_facts.hpp"
#include "duck_data.hpp"
#include "eola_site.hpp"
#include "missile_data.hpp"
#include "needle_data.hpp"
#include "peel_data.hpp"
#include "sortie_data.hpp"
#include "swan_data.hpp"
#include "tide_data.hpp"
#include "tide.hpp"
#include "gulf.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sim::campaign {
namespace {
using glm::vec3;
using play::emit, play::slot, play::ticks;
namespace tuning = sortie_data;
constexpr int duckSlot = int(tuning::duck_slot);
constexpr float turn = 2 * std::numbers::pi_v<float>;
constexpr vec3 north{0, 0, -1};

constexpr bool validSheets() {
    int expected = swans;
    for (const auto& sheet : stages) {
        if (sheet.number != expected++ || sheet.beats.size() != std::size_t(final) + 1) return false;
        for (const auto& beat : sheet.beats) {
            if (beat.wave.empty() == beat.gates.empty()) return false;
            std::array<bool, std::size_t(pool_sizes::vessels)> taken{};
            for (const auto& hull : beat.wave) {
                if (hull.slot < 0 || hull.slot >= duckSlot || hull.radius <= 0 || hull.period <= 0) return false;
                if (slot(taken,hull.slot)) return false;
                slot(taken,hull.slot) = true;
            }
            for (const auto& arch : beat.gates)
                if (arch.halfHeight <= 0 || arch.halfWidth <= 0) return false;
        }
    }
    return true;
}
static_assert(validSheets());
static_assert(duckSlot >= 0 && duckSlot < int(pool_sizes::vessels));
static_assert(2 * needle_data::guide_radius_m < bridge_facts::clearance_m);

vec3 local(int number, vec3 position, vec3 origin) {
    return plan(number).anchor - origin + courseVector(number, position);
}

void clear(Encounter& f, const State& player) {
    f.result = Result::won;
    f.medals = 1 | (f.clean ? 2 : 0) | (f.secret ? 4 : 0);
    if (f.clean) f.score += int(tuning::clean_points);
    emit(f, Cue::victory, player.position);
    emit(f, Cue::medal, player.position, f.medals);
}

void lose(Encounter& f, const State& player, Reason reason) {
    f.result = Result::lost;
    f.reason = reason;
    emit(f, Cue::failed, player.position, int(reason));
}

void mark(Encounter& f, vec3 origin) {
    const auto& beat = scene(f);
    f.hud.waypoint = beat.gates.empty() ? slot(f.vessels, beat.wave.front().slot).position
                                        : local(f.mission, gate(f).at, origin);
}

// The lead crosses the surveyed channel on a fixed line. Its altitude and
// tangent are interpolated between the actual gates, independent of stick
// noise, roll and camera look direction.
vec3 guidePoint(float station) {
    const auto& course = plan(precision);
    auto previous = course.beats.front().checkpoint;
    for (const auto& beat : course.beats) {
        for (const auto& marker : beat.gates) {
            if (station >= marker.at.z) {
                const auto amount = glm::smoothstep(0.f, 1.f, (previous.z - station) / (previous.z - marker.at.z));
                return {0, std::lerp(previous.y, marker.at.y, amount), station};
            }
            previous = marker.at;
        }
    }
    return {0, previous.y, station};
}

void guide(Encounter& f, const State& player, vec3 origin) {
    const auto ahead = courseVector(precision,north);
    const float along = glm::dot(player.position - (plan(precision).anchor - origin), ahead);
    const auto station = -along - needle_data::lead_m;
    const auto point = local(precision, guidePoint(station), origin);
    auto& lead = f.vessels[0];
    const auto next = local(precision, guidePoint(station - player.speed * tick), origin);
    lead.position = point;
    lead.velocity = (next - point) / tick;
    lead.heading = std::atan2(ahead.x, -ahead.z);
    lead.pitch = std::atan2(lead.velocity.y, player.speed);
}

void enter(Encounter& f, Beat beat, const State& player, vec3 origin) {
    f.beat = beat;
    f.beatTicks = 0;
    f.hud = {};
    f.stock.lockTicks = 0;
    f.stock.lock = 0;
    const auto& sheet = plan(f.mission);
    const auto& step = scene(f);
    for (const auto& target : step.wave) {
        auto position = local(f.mission, target.anchor, origin);
        if (target.kind == Kind::swan) position.y += eola_site::level_m;
        auto& v = slot(f.vessels, target.slot);
        v = play::inflatable(target.kind, position, target.radius);
        v.heading = std::atan2(target.drift.x, -target.drift.z);
        if (target.kind == Kind::bigPeel) f.reveal = 1;
    }
    if (!f.secret && !slot(f.vessels, duckSlot).active) {
        slot(f.vessels, duckSlot) = play::inflatable(Kind::duck, local(f.mission, sheet.secret, origin),
                                                    duck_data::body_m * tuning::duck_scale, true);
    }
    if (f.mission == precision) {
        f.vessels[0] = play::inflatable(Kind::guide, {}, needle_data::guide_radius_m, true);
        guide(f, player, origin);
    }
    if (survey(f)) {
        for (auto& shot : f.shots) shot.active = false;
    }
    mark(f, origin);
}

void complete(Encounter& f, const State& player, vec3 origin) {
    if (f.beat == final) {
        clear(f, player);
        return;
    }
    const auto next = Beat(int(f.beat) + 1);
    enter(f, next, player, origin);
    emit(f, Cue::checkpoint, player.position, int(next));
    // Rind speaks over the live reveal. A checkpoint restart uses the radio.
    if (!boss(f)) emit(f, Cue::line, player.position, int(next));
}

void transit(Encounter& f, const State& player, vec3 origin) {
    if (f.mission == precision) guide(f, player, origin);
    const auto& marker = gate(f);
    const auto delta = player.position - f.hud.waypoint;
    const auto forward = courseVector(f.mission,north);
    const auto right = courseVector(f.mission,{1,0,0});
    const float advance = glm::dot(forward,delta);
    const float east = glm::dot(right,delta);
    // Use a planar crossing. A marker behind the jet cannot score just
    // because a high frame rate kept the nose in its radius for many ticks.
    if (advance >= 0 && advance <= glm::dot(forward,player.velocity) * tick + tuning::gate_grace_m &&
        std::abs(east) <= marker.halfWidth && std::abs(delta.y) <= marker.halfHeight &&
        (f.mission != precision || std::abs(player.bank) <= glm::radians(needle_data::bank_limit_deg))) {
        f.score += int(tuning::gate_points);
        if (++f.hud.gate == int(scene(f).gates.size())) {
            --f.hud.gate;
            complete(f, player, origin);
        } else {
            mark(f, origin);
            emit(f, Cue::checkpoint, player.position, int(f.beat));
        }
    } else if (advance > tuning::gate_reverse_m && f.mission == precision) {
        // A side trip around the final escort can leave the sonar gate
        // behind us. There the pilot can circle back for a fresh run.
        lose(f, player, Reason::missedGate);
    }
}
} // namespace

vec3 courseVector(int number, vec3 offset) {
    if (number != precision) return offset;
    const auto along = glm::normalize(bridge_layout::axis);
    return along * offset.x + vec3(-along.z,0,along.x) * offset.z + vec3(0,offset.y,0);
}

const Gate& gate(const Encounter& f) {
    return scene(f).gates[std::size_t(f.hud.gate)];
}

float margin(const Encounter& f, vec3 absolute) {
    if (f.mission < swans) return rangeMargin(absolute);
    const auto& sheet = plan(f.mission);
    const auto delta = absolute - sheet.anchor;
    if (f.mission == submarine && outbound::active(f)) {
        const float area = peel_data::route_extent_m - glm::length(glm::vec2(delta.x,delta.z));
        return outbound::boats(f) ? std::min(area,peel_data::arm_east_m-delta.x) : area;
    }
    if (f.mission == precision && outbound::active(f))
        return needle_data::route_extent_m - glm::length(glm::vec2(delta.x,delta.z));
    if (f.mission == barges && outbound::active(f)) {
        const float area = tide_data::route_extent_m - glm::length(glm::vec2(delta.x,delta.z));
        return outbound::delivery(f) ? std::min(area,tide_data::west_limit_m-delta.x) : area;
    }
    if (outbound::patrol(f)) {
        const auto v = delta - swan_data::wing_center;
        return swan_data::flock_radius_m - glm::length(glm::vec2(v.x,v.z));
    }
    if (outbound::active(f)) return swan_data::route_extent_m - glm::length(glm::vec2(delta.x,delta.z));
    return sheet.extent - glm::length(glm::vec2(delta.x,delta.z));
}

void equip(Encounter& f) {
    if (f.mission == precision) f.stock = {};
    if (f.mission == swans) f.stock.oranges = 0;
    if (f.mission == barges) f.stock.missiles = 0;
}

Encounter launch(State& jet, int number, Beat from) {
    if (!valid(number, int(from))) return wetFeet(jet);
    if (number == 1) return wetFeet(jet, from);
    Encounter f;
    f.mission = number;
    f.campaign = true;
    const auto& sheet = plan(number);
    const auto& beat = sheet.beats[std::size_t(from)];
    const auto look = courseVector(number, forward(glm::radians(beat.heading),0));
    const auto pos = local(number, beat.checkpoint, {});
    jet = airStart(jet.mode, pos, std::atan2(look.x, -look.z), easy::cruise_mps, jet.jet);
    f.secondsLeft = sheet.limit;
    f.clean = from == Beat::departure;
    f.tanker = number != precision;
    f.juiceBox = local(number, sheet.tanker, {});
    play::supply(f, jet.jet);
    enter(f, from, jet, {});
    return f;
}

void patrol(Encounter& f, Vessel& v, int index) {
    if (v.kind == Kind::guide || v.pilot >= 0) return;
    const bool offshore = outbound::boats(f) || (f.mission == barges && outbound::active(f));
    const auto group = !offshore ? scene(f).wave :
                       f.mission == barges ? tide::convoy(f) : gulf::scouts(f);
    for (const auto& target : group) {
        if (target.slot != index) continue;
        const float time = float(f.beatTicks + int(!offshore)) * tick;
        const float phase = time * turn / target.period;
        const auto previous = v.position;
        v.position = v.anchor + target.drift * std::sin(phase);
        if (v.kind == Kind::swan) v.position.y += swan_data::bob_m * std::sin(time * turn / swan_data::bob_period_s);
        v.velocity = (v.position - previous) / tick;
        // Smooth out the slow turn at either end of the patrol, never snap
        // the bow through a half revolution in one tick.
        const float turnBand = tuning::patrol_turn;
        v.heading = std::atan2(target.drift.x, -target.drift.z) +
                    turn * .5f * glm::smoothstep(-turnBand, turnBand, -std::cos(phase));
        return;
    }
}

void arrive(Encounter& f, const State& player, glm::vec3 origin) {
    // Change the task, keeping the real pose, speed, clock and camera.
    f.route.phase = outbound::Phase::arrived;
    f.route.station = 0;
    f.vessels = {};
    f.popped = 0;
    f.tanker = f.mission != precision;
    f.juiceBox = local(f.mission,plan(f.mission).tanker,origin);
    enter(f,Beat::departure,player,origin);
    emit(f,Cue::checkpoint,player.position,int(f.beat));
    emit(f,Cue::line,player.position,int(f.beat));
}

// Every mission can be completed with all three medals without shooting
// the optional duck. This includes the entirely unarmed bridge flight.
void discover(Encounter& f, const State& player) {
    auto& toy = slot(f.vessels, duckSlot);
    if (f.secret || !toy.active || !toy.hidden || toy.kind != Kind::duck ||
        glm::length(toy.position - player.position) >= tuning::discovery_m) return;
    f.secret = true;
    f.score += int(tuning::duck_points);
    toy.active = false;
    emit(f, Cue::medal, player.position, 4);
}

void progress(Encounter& f, const State& player, const Environment& world) {
    const auto origin = runway::center - world.runwayCenter;
    const auto absolute = player.position + origin;
    const auto& sheet = plan(f.mission);
    ++f.beatTicks;
    const float limit = f.route.phase == outbound::Phase::arrived ? outbound::duration(f.mission) : sheet.limit;
    f.secondsLeft = std::max(0.f, limit - float(f.ticks) * tick);
    if (player.bounced || player.body.guard > 0) f.clean = false;
    if (player.bailed) return lose(f, player, player.juice >= 1 ? Reason::juiced : Reason::splash);
    if (f.ticks >= std::uint64_t(ticks(limit))) return lose(f, player, Reason::timeout);
    if (margin(f,absolute) < 0) return lose(f, player, Reason::leftCourse);
    discover(f, player);
    if (survey(f)) return transit(f, player, origin);
    if (f.hud.target >= 0) f.hud.waypoint = f.hud.aim;
    // Hidden rubber ducks are fly-by finds, independent of required waves.
    for (const auto& target : scene(f).wave)
        if (!slot(f.vessels,target.slot).flat) return;
    complete(f, player, origin);
}

void releaseGuide(Encounter& f, const State& player) {
    auto& hud = f.hud;
    hud.dropSolution = hud.inBasket = false;
    if (!hud.hasImpact || hud.target < 0 || f.mission != barges) return;
    const auto& v = slot(f.vessels, hud.target);
    const auto vx = player.velocity.x - v.velocity.x;
    const auto vz = player.velocity.z - v.velocity.z;
    const auto speed = std::hypot(vx,vz);
    if (speed < tuning::minimum_track_mps) return;
    const auto landing = v.position + v.velocity * hud.impactSeconds;
    const auto d = landing - hud.impact;
    hud.crossTrack = (d.z * vx - d.x * vz) / speed;
    hud.releaseIn = (d.x * vx + d.z * vz) / (speed * speed);
    hud.dropSolution = true;
    const float width = tide_data::burst_m + v.hull[0].radius;
    hud.inBasket = std::hypot(d.x,d.z) < width;
}

void defend(Encounter& f, const State& player) {
    if (f.mission != submarine || survey(f) || player.bailed) return;
    const float reaction = f.difficulty == Difficulty::mellow ? ai_mellow::reaction_s :
                           f.difficulty == Difficulty::tangy ? ai_tangy::reaction_s : ai_regular::reaction_s;
    const int start = ticks(peel_data::first_salvo_s + reaction);
    const int now = f.beatTicks - start;
    if (now < 0 || now % ticks(peel_data::return_fire_s + reaction) != 0) return;
    for (const auto& target : outbound::boats(f) ? gulf::scouts(f) : scene(f).wave) {
        const auto& v = slot(f.vessels, target.slot);
        if (!v.active || v.flat) continue;
        const auto delta = player.position - v.position;
        const auto length = glm::length(delta);
        if (length < 1 || length > peel_data::return_range_m) continue;
        const auto velocity = delta * (missile_data::incoming_speed_mps / length);
        const auto startAt = v.position + glm::normalize(delta) * v.hull[0].radius;
        (void)play::spawn(f, Shot::missile, startAt, velocity, -1, true);
        break;
    }
}
} // namespace sim::campaign
