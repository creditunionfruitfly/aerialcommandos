#include "sim/encounter.hpp"
#include "sim/fruit.hpp"
#include "ai_training.hpp"
#include "duck_data.hpp"
#include "gag_data.hpp"
#include "guns_data.hpp"
#include "juice_data.hpp"
#include "missile_data.hpp"
#include "orange_stock.hpp"
#include "pressure_data.hpp"
#include "wet_flight.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
using namespace sim;
using play::ticks;
constexpr int hz = static_cast<int>(easy::tick_hz);
bool ok = true;

void expect(bool passed, const char* message) {
    if (!passed) std::fprintf(stderr, "%s\n", message);
    ok &= passed;
}

int cue(const Encounter& f, Cue kind) {
    for (int i = 0; i < f.eventCount; ++i)
        if (play::slot(f.events, i).cue == kind) return play::slot(f.events, i).subject;
    return -2;
}

void loads() {
    for(const auto& [type, capacity] : std::array{std::pair{Jet::tangent,orange_stock::tangent},
        std::pair{Jet::pulpWagon,orange_stock::pulp_wagon}, std::pair{Jet::zephyrPeel,orange_stock::zephyr_peel}}) {
        auto player=onRunway(Mode::easy,type);
        auto mission=wetFeet(player);
        auto range=practice(type,true);
        const auto full=loadout(type);
        expect(full.oranges==int(capacity)&&full.missiles==int(missile_data::carried),"Rack geometry disagrees with loadout");
        for(const auto* stock:{&mission.stock,&range.stock})
            expect(stock->oranges==full.oranges&&stock->missiles==full.missiles,"Incorrect stores at launch");
        expect(player.jet==type,"Campaign changed the selected jet");

        // Drain both stores independently. Keep the fruit in flight while
        // shooting so a changing inventory cannot move earlier releases.
        player=airStart(Mode::easy,{0,500,0},0,180,type);
        auto stage=practice(type);
        stage.vessels[0]=play::inflatable(Kind::duck,{0,500,-3800},65);
        int oranges=full.oranges, missiles=full.missiles;
        for(int n=0;n<full.missiles*(ticks(missile_data::lock_s)+1);++n) {
            combat(stage,player,{.missile=true,.orange=true});
            const auto check=[&](int slot, int rack) {
                const auto& shot=play::slot(stage.shots,slot);
                expect(shot.active&&shot.release.jet==type&&shot.release.rack==rack,"Release on the wrong socket");
                expect(shot.position==player.position,"A visual offset leaked into simulation");
            };
            if(int slot=cue(stage,Cue::droppedOrange);slot>=0)check(slot,oranges--);
            if(int slot=cue(stage,Cue::firedMissile);slot>=0)check(slot,full.oranges+missiles--);
        }
        expect(oranges==0&&missiles==0&&stage.stock.oranges==0&&stage.stock.missiles==0,"Incomplete rack drain");
        auto& first=stage.shots.front();
        expect(first.active&&first.release.rack==full.oranges,"Release followed inventory");
        first.active=false;
        const auto replacement=play::spawn(stage,Shot::carrot,player.position,player.velocity);
        expect(replacement==0&&!first.release.rack,"Reused pool slot kept an old rack");
    }
}

void checkpoints() {
    auto player = onRunway();
    for (const auto beat : {Beat::range, Beat::parade}) {
        const auto fight = wetFeet(player, beat);
        const bool range = beat == Beat::range;
        const auto expected = range ? duck_data::leader : duck_data::left;
        expect(fight.hud.waypoint == expected && fight.vessels[range ? 0u : 1u].anchor == expected &&
               fight.vessels[3].anchor == duck_data::secret, "Checkpoint moved the starting formation");
    }
}

void belt() {
    auto player = airStart(Mode::sim, {0, 800, 0});
    auto fight = practice();
    expect(std::none_of(fight.vessels.begin(), fight.vessels.end(), [](auto& v) { return v.active; }),
           "Free flight contains opponents");
    int rounds = 0;
    for (int i = 0; i < hz; ++i) {
        combat(fight, player, {.guns = true});
        const int n = cue(fight, Cue::shot);
        if (n < 0) continue;
        const auto& round = play::slot(fight.shots, n);
        expect(round.glow == (++rounds % 5 == 0), "Glow cadence");
        expect(std::abs(glm::length(round.velocity - player.velocity) - guns_data::muzzle_mps) < .001f,
               "Carrot did not inherit aircraft velocity");
    }
    expect(rounds == static_cast<int>(guns_data::rounds_per_s), "Carrot rate");
    expect(fight.shots[0].velocity.y < fight.shots[1].velocity.y, "Carrot does not fall");
    for (int i = 0; i < 3 * hz && !fight.stock.overheated; ++i) combat(fight, player, {.guns = true});
    expect(cue(fight, Cue::steam) != -2 && fight.stock.rounds == static_cast<int>(guns_data::burst_rounds),
           "Hot belt did not steam at the configured burst limit");
    combat(fight, player, {.guns = true});
    expect(cue(fight, Cue::shot) == -2, "Hot gun fired");
    for (int i = 0; i < 4 * hz; ++i) combat(fight, player, {});
    expect(!fight.stock.overheated && fight.stock.heat == 0, "Cooling");
    expect(std::none_of(fight.shots.begin(), fight.shots.end(), [](auto& s) { return s.active; }), "Lifetime");
}

void locking() {
    auto player = airStart(Mode::easy, {0, 500, 0});
    auto fight = practice();
    fight.vessels[0] = play::inflatable(Kind::duck, {0, 500, -4100}, 65);
    fight.vessels[1] = play::inflatable(Kind::duck, {0, 500, -1300}, 65);
    fight.vessels[2] = play::inflatable(Kind::duck, {900, 500, 0}, 65);
    for (int i = 0; i < 2 * hz; ++i) combat(fight, player, {});
    expect(fight.stock.lock == 0, "Out-of-range lock");
    combat(fight, player, {.lock = true});
    for (int i = 1; i < ticks(missile_data::lock_s) - 1; ++i) combat(fight, player, {});
    expect(fight.stock.lock > 0 && fight.stock.lock < 1, "Lock completed early");
    combat(fight, player, {});
    expect(cue(fight, Cue::lock) == 1 && fight.stock.lock == 1, "No lock notification");
    combat(fight, player, {.missile = true});
    const int ride = fight.hud.ride;
    expect(ride >= 0 && fight.stock.missiles == 3, "Locked fruit did not launch");
    combat(fight, player, {.missile = true, .lock = true});
    expect(fight.stock.missiles == 3 && fight.hud.target == 2 && fight.stock.lock == 0, "Stale lock");
    for (int i = 0; i < 4 * hz; ++i) combat(fight, player, {});
    expect(fight.vessels[1].flat && fight.hud.ride < 0 && fight.stock.lock == 0,
           "Seeker failed or off-axis target locked");
    const int index = play::spawn(fight, Shot::missile, {0, 300, 100}, {0, 0, 620});
    for (int i = 0; i < ticks(missile_data::give_up_s) - 1; ++i) combat(fight, player, {});
    expect(index >= 0 && play::slot(fight.shots, index).active, "Seeker gave up early");
    combat(fight, player, {});
    expect(index >= 0 && !play::slot(fight.shots, index).active, "Seeker did not expire");
}

void balloons() {
    Encounter fight;
    auto& vessel = fight.vessels[0];
    vessel = play::inflatable(Kind::pith, {0, 600, 0}, ai_training::sentry_radius_m);
    const glm::vec3 start{0, 600, -200}, end{0, 600, 200};
    expect(play::hit(fight, Shot::carrot, start, end, 0), "Swept hit missed a complete balloon");
    expect(vessel.hull[0].pressure < 1 && vessel.hull[1].pressure == 1, "Nearest chamber selection");
    const float leak = vessel.hull[0].leak;
    for (int i = 0; i < 5 * hz; ++i) play::inflatables(fight, {}, {});
    expect(!vessel.flat && vessel.hull[0].pressure == 0 && vessel.hull[1].pressure == 1, "Marked chambers");
    expect(play::hit(fight, Shot::orange, start, end, 0) && vessel.hull[1].leak > leak,
           "Orange did not tear a larger hole");
    for (int i = 0; i < hz; ++i) play::inflatables(fight, {}, {});
    expect(vessel.flat && fight.popped == 1 && vessel.fold > 0 && fight.crew[0].umbrella, "Pop and escape");
    expect(!play::hit(fight, Shot::carrot, start, end, 0), "Flat vessel or crew still targetable");
    for (int i = 0; i < 2 * hz; ++i) play::inflatables(fight, {}, {});
    expect(!vessel.active && fight.popped == 1, "Duplicate pop or slot not released");
    vessel = play::inflatable(Kind::duck, {0, 600, 0}, 30, true);
    expect(play::hit(fight, Shot::orange, start, end, 0), "Secret duck unreachable");
    for (int i = 0; i < hz; ++i) play::inflatables(fight, {}, {});
    expect(fight.secret, "Secret medal missing");
}

void service() {
    auto player = airStart(Mode::easy, {0, 450, 0}, 0, 180, Jet::pulpWagon);
    auto fight = practice(player.jet);
    expect(fight.stock.oranges == static_cast<int>(orange_stock::pulp_wagon), "Strike loadout");
    combat(fight, player, {.orange = true});
    expect(fight.stock.oranges == 23 && fight.hud.hasImpact, "Drop or impact cue");
    const auto mark = fight.hud.impact;
    bool landed = false;
    for (int i = 0; i < 20 * hz && !landed; ++i) {
        combat(fight, player, {});
        if (cue(fight, Cue::splash) == static_cast<int>(Shot::orange)) {
            landed = true;
            expect(glm::length(fight.events.front().position - mark) < 3, "Drop missed impact cue");
        }
    }
    expect(landed, "Missing crown splash");
    play::spawn(fight, Shot::missile, {0, 450, -500}, {0, 0, 340}, -1, true);
    combat(fight, player, {.flares = true});
    expect(fight.hud.incoming && fight.stock.flares == 11, "No incoming warning or peel");
    for (int i = 0; i < 4 * hz; ++i) combat(fight, player, {});
    expect(!fight.hud.incoming && player.juice == 0, "Peel failed to draw off incoming fruit");
    for (int i = 0; i < 3; ++i) play::spawn(fight, Shot::juice, {0, 450, -1}, {0, 0, 280}, -1, true);
    combat(fight, player, {});
    expect(player.canopy > 0 && player.intake > 0 && player.flapJam > 0 && player.juice > 0,
           "Temporary juice effects");
    fight.tanker = true;
    fight.juiceBox = player.position + glm::vec3(300, 0, 0);
    for (int i = 0; i < ticks(juice_data::rearm_s); ++i) combat(fight, player, {});
    expect(cue(fight, Cue::rearmed) != -2 && player.juice == 0 && player.flapJam == 0 &&
           player.canopy == 0 && player.intake == 0 && fight.stock.oranges == 24 && fight.stock.flares == 12,
           "Juice Box did not service the jet");
    for (int i = 0; i < 5; ++i) play::damage(fight, player, Shot::juice);
    expect(player.bailed && cue(fight, Cue::juiced) != -2, "Full juice must release the pool float");
    // A late rescue must not make a running view wait for the new
    // aircraft's clock to catch up with the old one.
    player.ticks = 10 * 60 * hz;
    const auto wait = ticks(juice_data::respawn_s);
    int rescues = 0;
    for (int i = 0; i < wait; ++i) {
        const auto before = player.ticks;
        step(player, {});
        combat(fight, player, {});
        expect(player.ticks == before + 1, "Rescue rewound the flight clock");
        if (cue(fight, Cue::rescue) != -2) ++rescues;
    }
    expect(!player.bailed && player.juice == 0 && player.jet == Jet::pulpWagon && rescues == 1,
           "Practice restart");
}

void pilots() {
    auto flight = practice(Jet::tangent, true);
    State player;
    const auto before = flight.pilots[0].flight;
    player.position = before.position + glm::vec3{2000, 0, 0};
    play::pilots(flight, player, {}, {});
    auto expected = before;
    step(expected, flight.pilots[0].input);
    expect(flight.pilots[0].flight == expected && flight.pilots[0].maneuver == Maneuver::patrol,
           "Pilot did not use unmodified Easy physics");
    const auto choose = [&](glm::vec3 offset, int time) {
        auto f = practice(Jet::tangent, true);
        f.ticks = static_cast<std::uint64_t>(time * hz);
        f.provoked = 100;
        player.position = f.pilots[0].flight.position + offset;
        play::pilots(f, player, {}, {});
        return f.pilots[0].maneuver;
    };
    expect(choose({1000, 0, 0}, 5) == Maneuver::intercept, "Intercept score");
    expect(choose({20, 0, 0}, 5) == Maneuver::evade, "Evasion score");
    expect(choose({800, -200, 0}, 5) == Maneuver::bombingRun, "Dive score");
    expect(choose({2000, 0, 0}, 0) == Maneuver::showingOff, "Show-off score");
    auto obstructed = practice(Jet::tangent, true);
    play::pilots(obstructed, player, {}, {.blocked = [](glm::vec3, glm::vec3, float) { return true; }});
    expect(obstructed.pilots[0].flight.body.stick.x > 0, "Clearance sweep did not command climb");
}

void flyby() {
    auto player = airStart(Mode::sim, {0, 80, 0});
    auto f = practice(Jet::tangent, true);
    f.shots[0].active = true;
    f.shots[0].position = player.position;
    f.shots[0].enemy = true;
    f.hud.incoming = true;
    f.bottle.running = true;
    f.stock.lock = 1;
    const auto before = f.stock;
    combat(f, player, {.guns = true, .missile = true, .orange = true, .flares = true, .lock = true}, {.noBail = true});
    expect(!f.shots[0].active && !f.hud.incoming && !f.bottle.running && f.eventCount == 0 &&
               f.stock.lock == 0 && f.stock.rounds == before.rounds && f.stock.missiles == before.missiles &&
               f.stock.oranges == before.oranges && f.stock.flares == before.flares &&
               !player.bailed && player.juice == 0, "A protected flyby must stay quiet");
}

void edgeOfRange() {
    const glm::vec3 origin{0,0,-8192};
    const Environment local{.runwayCenter=runway::center-origin};
    const glm::vec3 end{0,300,wet_flight::north_m};
    auto jet=airStart(Mode::easy,end-origin);
    auto range=practice(Jet::tangent,true);
    Encounter inactive;
    shift(inactive,origin);
    expect(inactive.vessels.front().position==-origin && inactive.vessels.front().anchor==-origin &&
           inactive.juiceBox==-origin && inactive.hud.aim==-origin && inactive.hud.waypoint==-origin,
           "Dormant objects must share the same initial origin as the active aircraft");
    shift(range,origin);
    expect(rangeMargin(end)==0,"Exact edge must stay on the range");
    const auto fruit=play::spawn(range,Shot::carrot,jet.position,{0,0,-600});
    combat(range,jet,{},local);
    expect(range.result==Result::flying && fruit>=0 && !play::slot(range.shots,fruit).active,
           "A carrot crossed the edge of the range");
    const int oranges=range.stock.oranges;
    jet.position.z-=1;
    combat(range,jet,{.guns=true,.orange=true},local);
    expect(range.result==Result::lost && range.reason==Reason::leftCourse && range.stock.oranges==oranges,
           "Practice continued outside the relocated training box");
    auto free=practice();
    combat(free,jet,{},local);
    expect(free.result==Result::flying,"Range rule restricted Free Flight");
}

void gags() {
    auto player = airStart(Mode::easy, {0, 320, 0});
    const auto saved = player;
    Encounter f;
    f.campaign = true;
    f.sinceHit = 10 * hz;
    f.bottle.waitTicks = 60 * hz;
    play::bottle(f, player, false);
    expect(cue(f, Cue::rattle) == 1 && !f.bottle.visible && f.bottle.seconds < 0, "Rattle lead");
    for (int i = 0; i < ticks(gag_data::rattle_lead_before_picture_s); ++i) play::bottle(f, player, false);
    expect(cue(f, Cue::vitamins) == 1 && f.bottle.visible && f.bottle.seconds == 0, "First mouthful");
    f.hud.incoming = true;
    play::bottle(f, player, false);
    expect(!f.bottle.visible && cue(f, Cue::stowed) != -2, "No clear view when chased");
    f.hud.incoming = false;
    for (int i = 0; i < ticks(gag_data::dogfight_apart_s) - 1; ++i) play::bottle(f, player, false);
    expect(!f.bottle.running, "Mouthfuls too close together");
    play::bottle(f, player, true);
    expect(!f.bottle.running, "Interrupted an order");
    for (int i = 0; i < 5 * hz; ++i) play::bottle(f, player, false);
    expect(cue(f, Cue::gulp) == 2 && !f.bottle.visible, "Second gulp timing");
    for (int i = 0; i < 200 * hz; ++i) play::bottle(f, player, false);
    expect(f.bottle.count == 2 && saved == player, "Gag count or aircraft state");
    player = onRunway();
    for (int i = 0; i < ticks(gag_data::idle_after_s); ++i) combat(f, player, {});
    expect(f.bottle.idle && f.bottle.visible, "Ramp idle");
}
} // namespace

int main() {
    loads();
    checkpoints();
    belt();
    locking();
    balloons();
    service();
    pilots();
    flyby();
    edgeOfRange();
    gags();
    return ok ? 0 : 1;
}
