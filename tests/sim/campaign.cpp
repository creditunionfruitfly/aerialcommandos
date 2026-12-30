#include "sim/campaign.hpp"
#include "sim/encounter.hpp"
#include "sortie_data.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using namespace sim;
namespace route = sim::campaign;
bool ok = true;
void expect(bool test, const char* why) {
    if (!test) std::fprintf(stderr,"%s\n",why);
    ok &= test;
}
constexpr CombatInput every{true,true,true,true,true,false};
bool empty(const Encounter& f) {
    return !std::ranges::any_of(f.shots, &Projectile::active) &&
           !std::ranges::any_of(f.crew, &Crew::active) &&
           !f.hud.hasImpact && !f.hud.hasLead && f.hud.target == -1 && !f.hud.incoming;
}

void plans() {
    static_assert(route::last == 5);
    static_assert(route::valid(1,3) && !route::valid(2,3) && !route::valid(0,0) && !route::valid(6,0));
    for (const auto& s : route::stages) {
        for (int i = 0; i < int(s.beats.size()); ++i) {
            auto aircraft = onRunway(Mode::sim,Jet::zephyrPeel);
            const auto start = route::launch(aircraft,s.number,Beat(i));
            expect(start.campaign && start.mission == s.number && start.beat == Beat(i) &&
                   start.clean == (i == 0) && !aircraft.grounded && aircraft.mode == Mode::sim &&
                   aircraft.jet == Jet::zephyrPeel, "Checkpoint changed the selected pilot");
            expect(route::margin(start,aircraft.position) > s.warning &&
                   !route::scene(start).instruction.empty() && !route::scene(start).cue.empty(),
                   "Unsafe start or empty objective");
            const auto aim = start.hud.waypoint-aircraft.position;
            expect(glm::dot(aim, aircraft.velocity) > 0, "Checkpoint faces away from its first objective");
            auto retry = start;
            auto jet = aircraft;
            combat(retry,jet,every);
            expect(retry.result == Result::flying,"Checkpoint immediately fails");
            if (route::survey(start)) expect(empty(retry), "Weapons or lock leaked into transit");
            auto left = start;
            jet = aircraft;
            jet.position = s.anchor + glm::vec3(s.extent + 100, 500, 0);
            combat(left,jet,{});
            expect(left.result == Result::lost && left.reason == Reason::leftCourse && !left.medals,
                   "Leaving a mission did not end the sortie");
            auto expired = start;
            jet = aircraft;
            expired.ticks = std::uint64_t(play::ticks(s.limit)-1);
            combat(expired,jet,{});
            expect(expired.result == Result::lost && expired.reason == Reason::timeout && !expired.medals,
                   "Mission timer was reset by a checkpoint");
        }
    }
}

void finders() {
    for (const auto& s : route::stages) {
        auto jet = onRunway();
        auto f = route::launch(jet,s.number);
        const auto point = play::slot(f.vessels,int(sortie_data::duck_slot)).position;
        expect(!play::hit(f,Shot::missile,point,point,0),"Secret is a flyby, never a target");
        // Collect on a valid leg with no discharge. Other gates remain compulsory.
        if (s.number == route::precision) {
            for (int i = 0; i < 2; ++i) {
                jet.position = f.hud.waypoint;
                combat(f,jet,{});
            }
        }
        jet.position = point;
        combat(f,jet,{});
        expect(f.secret && f.result == Result::flying && !f.popped && !f.hits,
               "A rubber duck could not be collected without using a weapon");
        const int score = f.score;
        combat(f,jet,{});
        expect(f.score == score,"Separate ticks scored the same duck twice");
    }
}

void quiet() {
    auto jet = onRunway(Mode::sim);
    auto f = route::launch(jet,route::precision);
    expect(f.stock.missiles == 0 && f.stock.oranges == 0 && f.stock.flares == 0 && !f.tanker,
           "The precision chase must start with empty racks");
    const auto next = [&] {
        jet.position = f.hud.waypoint;
        combat(f,jet,every,{.noBail = true});
        expect(empty(f) && !jet.bailed && !f.bottle.visible && !f.hits && !f.impacts,
               "The bridge chase must be peaceful with every trigger held");
    };
    next();
    next();
    next();
    expect(f.beat == Beat::range,"Approach did not lead to the span");
    auto missed = f;
    jet.position = f.hud.waypoint + route::courseVector(route::precision,{0,100,-40});
    combat(missed,jet,every,{.noBail = true});
    expect(missed.result == Result::lost && missed.reason == Reason::missedGate &&
           !missed.medals && empty(missed) && !jet.bailed,"A missed gate needs a quiet retry");
    next();
    next();
    next();
    expect(f.result == Result::won && f.medals == 3,"Precision chase should award clean and finish medals");
}

void restrictions() {
    for (const int n : {route::swans, route::barges}) {
        auto jet = onRunway();
        auto f = route::launch(jet,n);
        jet.position = f.hud.waypoint - forward(jet.heading,0) * 2100.f + glm::vec3(0,300,0);
        const Environment wall{.obstacle = [](glm::vec3,glm::vec3,float) {return true;}};
        for (int i = 0; i < play::ticks(3); ++i) combat(f,jet,every,wall);
        expect(!f.hits && f.popped == 0 && !f.stock.rounds && !f.stock.lock,
               "The firing line crossed protected scenery");
        if (n == route::swans)
            expect(f.hud.obstructed && !f.stock.oranges,"The swan lock ignored an intervening building");
        if (n == route::barges)
            expect(!f.stock.missiles,"High Tide should require timed drops");
    }
}
} // namespace

int main() {
    plans();
    finders();
    quiet();
    restrictions();
    return ok ? 0 : 1;
}
