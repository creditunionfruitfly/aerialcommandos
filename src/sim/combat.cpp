#include "encounter.hpp"
#include "campaign.hpp"
#include "ai_training.hpp"
#include "duck_data.hpp"
#include "gag_data.hpp"
#include "gag_limits.hpp"
#include "handling.hpp"
#include "juice_data.hpp"
#include "sortie_data.hpp"
#include "wet_flight.hpp"
#include <algorithm>
#include <cmath>

namespace sim {
float rangeMargin(glm::vec3 p) {
    using namespace wet_flight;
    return std::min({p.x-west_m,east_m-p.x,p.z-north_m,south_m-p.z});
}
namespace play {
namespace {
namespace wet = wet_flight;
namespace duck = duck_data;
namespace gag = gag_data;
namespace limits = gag_limits;

void begin(Encounter& f, Beat beat, glm::vec3 origin) {
    f.beat = beat;
    f.beatTicks = 0;
    if (beat == Beat::range) {
        f.vessels[0] = inflatable(Kind::duck, duck::leader - origin, duck::body_m);
        f.hud.waypoint = f.vessels[0].position;
    }
    if (beat == Beat::parade) {
        f.vessels[1] = inflatable(Kind::duck, duck::left - origin, duck::body_m);
        f.vessels[2] = inflatable(Kind::duck, duck::right - origin, duck::body_m);
        f.vessels[1].path = 1;
        f.vessels[2].path = 2;
        f.hud.waypoint = f.vessels[1].position;
    }
    auto& toy = slot(f.vessels, int(sortie_data::duck_slot));
    if (beat != Beat::departure && !f.secret && !toy.active)
        toy = inflatable(Kind::duck, duck::secret - origin, duck::body_m * duck::secret_scale, true);
    f.hud.target = f.hud.chamber = -1;
    f.hud.hasLead = false;
    f.stock.lock = 0;
    f.stock.lockTicks = 0;
}

void checkpoint(Encounter& f, Beat next, glm::vec3 position, glm::vec3 origin) {
    begin(f, next, origin);
    emit(f, Cue::checkpoint, position, static_cast<int>(next));
    emit(f, Cue::line, position, static_cast<int>(next));
}

void fail(Encounter& f, Reason reason, glm::vec3 position) {
    f.result = Result::lost;
    f.reason = reason;
    emit(f, Cue::failed, position, static_cast<int>(reason));
}

void stow(Encounter& f, glm::vec3 position) {
    auto& b = f.bottle;
    if (!b.running) return;
    b.visible = b.running = b.idle = false;
    b.waitTicks = b.idleTicks = 0;
    emit(f, Cue::stowed, position);
}

void idle(Encounter& f, const State& player) {
    auto& b = f.bottle;
    if (b.running && !b.idle) stow(f, player.position);
    if (!b.running && ++b.idleTicks >= ticks(gag::idle_after_s)) {
        b.running = b.visible = b.idle = true;
        b.fill = 0;
        b.elapsed = 0;
        b.idleVariant = (b.idleVariant + 1) % static_cast<int>(gag::idle_variants);
        emit(f, Cue::idle, player.position, b.idleVariant);
    }
    if (b.idle) {
        b.seconds = static_cast<float>(b.elapsed++) * tick;
        if (b.elapsed >= ticks(gag::idle_seconds)) stow(f, player.position);
    }
}
} // namespace

void mission(Encounter& f, const State& player, const Environment& world) {
    const auto origin = runway::center - world.runwayCenter;
    const auto position = player.position + origin;
    f.secondsLeft = std::max(0.f, wet::limit_s - static_cast<float>(f.ticks) * tick);
    if (player.bounced) f.clean = false;
    if (player.bailed) {
        fail(f, player.juice >= 1 ? Reason::juiced : Reason::splash, player.position);
        return;
    }
    if (f.ticks >= static_cast<std::uint64_t>(ticks(wet::limit_s))) {
        fail(f, Reason::timeout, player.position);
        return;
    }
    campaign::discover(f, player);
    ++f.beatTicks;
    if (f.beat == Beat::departure && player.liftedOff)
        checkpoint(f, Beat::range, player.position, origin);
    else if (f.beat == Beat::range && f.vessels[0].flat)
        checkpoint(f, Beat::parade, player.position, origin);
    else if (f.beat == Beat::parade && f.vessels[1].flat && f.vessels[2].flat)
        checkpoint(f, Beat::approach, player.position, origin);

    if (f.beat == Beat::range || f.beat == Beat::parade) {
        if (f.hud.target >= 0) f.hud.waypoint = f.hud.aim;
        return;
    }
    if (f.beat != Beat::approach) return;
    if (player.landing || position.z >= runway::approach.z - wet::approach_lock_m) f.returning = true;
    auto waypoint = wet::downwind;
    if (position.x < 0) waypoint.x = -waypoint.x;
    if (f.returning) waypoint = runway::approach;
    if (player.landing || player.grounded ||
        (f.returning && position.z < runway::approach.z && std::abs(position.x) < handling::approach_width_m))
        waypoint = runway::center + glm::vec3{0, runway::wheel_height_m, handling::touchdown_south_m};
    f.hud.waypoint = waypoint - origin;
    if (player.landed && player.grounded && glm::length(player.velocity) <= handling::stopped_mps) {
        f.result = Result::won;
        f.medals = 1 | (f.clean ? 2 : 0) | (f.secret ? 4 : 0);
        emit(f, Cue::victory, player.position);
        emit(f, Cue::medal, player.position, f.medals);
    }
}

void bottle(Encounter& f, const State& player, bool order) {
    auto& b = f.bottle;
    // An interrupted gag never touches the stick, pilot health or loadout.
    if (f.result != Result::flying || player.bailed) {
        stow(f, player.position);
        return;
    }
    if (player.grounded && !player.body.departing && player.throttle == 0 &&
        glm::length(player.velocity) < handling::stopped_mps) {
        idle(f, player);
        return;
    }
    b.idleTicks = 0;
    if (b.idle) stow(f, player.position);
    ++b.waitTicks;
    const bool clear = f.campaign && !order && !f.hud.incoming &&
                       f.sinceHit >= ticks(limits::since_hit_s) && player.position.y >= limits::height_below_m &&
                       std::abs(player.load) <= limits::load_above_g && player.gear == 0 && !player.grounded;
    if (!clear) {
        stow(f, player.position);
        return;
    }
    if (!b.running) {
        const float delay = b.count == 0 ? wet::first_gag_s : gag::dogfight_apart_s;
        if (b.count >= static_cast<int>(gag::dogfight_most_per_mission) || b.waitTicks < ticks(delay)) return;
        b.running = true;
        b.elapsed = -ticks(gag::rattle_lead_before_picture_s);
        b.fill = b.count == 0 ? gag::fill_0 : gag::fill_1;
        ++b.count;
        emit(f, Cue::rattle, player.position, b.count);
    }
    b.floating = player.load < gag::dogfight_floating_paths_below_g;
    b.seconds = static_cast<float>(b.elapsed) * tick;
    b.visible = b.elapsed >= 0;
    if (b.elapsed == 0) emit(f, Cue::vitamins, player.position, ++b.mouthfuls);
    if (b.elapsed == ticks(gag::dogfight_seconds * wet::gulp_fraction)) {
        b.fill = b.count == 1 ? gag::fill_1 : gag::fill_2;
        emit(f, Cue::gulp, player.position, b.mouthfuls);
    }
    if (++b.elapsed >= ticks(gag::dogfight_seconds)) stow(f, player.position);
}
} // namespace play

Encounter wetFeet(State& player, Beat from) {
    Encounter f;
    f.mission = 1;
    f.campaign = f.tanker = true;
    f.juiceBox = ai_training::juice_box;
    f.secondsLeft = wet_flight::limit_s;
    f.clean = from == Beat::departure;
    play::supply(f, player.jet);
    play::begin(f, from, glm::vec3(0.f));
    switch (from) {
    case Beat::departure: player = onRunway(player.mode, player.jet); break;
    case Beat::range:
        player = airStart(player.mode, wet_flight::range_air_start, 0, easy::cruise_mps, player.jet);
        break;
    case Beat::parade:
        player = airStart(player.mode, wet_flight::parade_air_start, 0, easy::cruise_mps, player.jet);
        break;
    case Beat::approach:
        f.returning = true;
        f.hud.waypoint = runway::approach;
        player = approach(player.mode, player.jet);
        break;
    }
    return f;
}

Encounter practice(Jet jet, bool sparring) {
    Encounter f;
    f.sparring = sparring;
    f.tanker = sparring;
    f.juiceBox = ai_training::juice_box;
    play::supply(f, jet);
    if (sparring) play::populate(f);
    return f;
}

void combat(Encounter& f, State& player, const CombatInput& input, const Environment& world, const Terrain& terrain) {
    f.eventCount = 0;
    if (f.result != Result::flying) return;
    ++f.ticks;
    if (f.sinceHit < play::ticks(gag_limits::since_hit_s)) ++f.sinceHit;
    if (outbound::active(f)) {
        outbound::advance(f, player, input, world, terrain);
        return;
    }
    if (f.mission >= campaign::swans) {
        // A precision chase is entirely quiet, including outside the bridge
        // protection radius. The gate checks still run inside it.
        const bool quiet = campaign::survey(f) || world.noBail;
        if (world.noBail) {
            for (auto& shot : f.shots) shot.active = false;
            f.stock.lock = 0;
            f.stock.lockTicks = 0;
            f.hud.incoming = false;
        } else if (!quiet) {
            play::inflatables(f, world, terrain);
            campaign::defend(f, player);
            play::fire(f, player, input, world, terrain);
            campaign::releaseGuide(f, player);
        } else if (f.mission == campaign::submarine) {
            play::inflatables(f, world, terrain);
            play::service(f, player);
        }
        const auto before = f.beat;
        campaign::progress(f, player, world);
        play::bottle(f, player, quiet || input.order || before != f.beat);
        return;
    }
    const bool out = (f.sparring || f.campaign) &&
                     rangeMargin(player.position + (runway::center - world.runwayCenter)) < 0;
    if (world.noBail || out) {
        // A protected flyby is always quiet, including a round in flight
        // from before the boundary or a key held while entering it.
        for (auto& shot : f.shots) shot.active = false;
        f.stock.lock = 0;
        f.stock.lockTicks = 0;
        f.hud = {};
        f.bottle = {};
        if (out && !world.noBail) play::fail(f, Reason::leftCourse, player.position);
        return;
    }
    if (f.sparring) play::pilots(f, player, world, terrain);
    play::inflatables(f, world, terrain);
    play::fire(f, player, input, world, terrain);
    const auto before = f.beat;
    if (f.campaign) play::mission(f, player, world);
    else if (player.bailed && ++f.respawn >= play::ticks(juice_data::respawn_s)) {
        const auto origin = runway::center - world.runwayCenter;
        // Replace the aircraft without restarting the view and weather clocks.
        const auto elapsed = player.ticks;
        player = airStart(player.mode, glm::vec3{0, easy::start_height_m, 0} - origin, 0, easy::cruise_mps, player.jet);
        player.ticks = elapsed;
        f.respawn = 0;
        play::supply(f, player.jet);
        play::emit(f, Cue::rescue, player.position);
    }
    play::bottle(f, player, input.order || before != f.beat);
}

void shift(Encounter& f, glm::vec3 delta) {
    for (auto& v : f.vessels) {
        v.position -= delta;
        v.anchor -= delta;
    }
    for (auto& p : f.pilots) p.flight.position -= delta;
    for (auto& p : f.shots) if (p.active) p.position -= delta;
    for (auto& p : f.crew) if (p.active) p.position -= delta;
    for (int i = 0; i < f.eventCount; ++i) play::slot(f.events, i).position -= delta;
    f.juiceBox -= delta;
    f.hud.aim -= delta;
    f.hud.lead -= delta;
    f.hud.impact -= delta;
    f.hud.waypoint -= delta;
    if (outbound::active(f)) f.route.alternate -= delta;
}
} // namespace sim
