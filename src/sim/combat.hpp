#pragma once
#include "flight.hpp"
#include "pool_sizes.hpp"
#include <array>
#include <cstdint>

namespace sim {
enum class Beat { departure, range, parade, approach };
enum class Result { flying, won, lost };
enum class Reason { none, splash, juiced, timeout, leftCourse, missedGate };
enum class Kind { duck, rindcraft, pith, peelboat, barge, swan, guide, bigPeel };
enum class Shot { carrot, missile, orange, peel, juice };
enum class Maneuver { patrol, intercept, evade, bombingRun, showingOff };
enum class Difficulty { mellow, regular, tangy };
enum class Cue {
    shot, firedMissile, droppedOrange, peel, lock, steam, puncture, pop, crew, splash, rescue,
    juiced, rearmed, checkpoint, victory, failed, rattle, vitamins, gulp, stowed, idle, incoming, medal, line, hit, leak
};

struct CombatInput {
    bool guns{}; // Held
    bool missile{}, orange{}, flares{}, lock{}; // Pressed edges. T held is a camera choice.
    bool order{}; // An essential mission radio line is playing.
};

struct Stock {
    int missiles{}, oranges{}, flares{};
    float heat{}, lock{}, rearm{}; // 0..1
    bool overheated{};
    float heatUnits{}; // One unit per round, so the burst limit lands on an exact tick.
    int rounds{}, gunWait{}, lockTicks{}, rearmTicks{};
};

struct Chamber {
    glm::vec3 offset{0.f}; // Vessel axes, +X right, +Y up, -Z forward.
    float radius{}, pressure{1}, leak{};
    bool marked{};
};

struct Vessel {
    Kind kind{};
    bool active{}, flat{}, hidden{};
    int chambers{}, path{}, cooldown{};
    std::array<Chamber, int(pool_sizes::chambers)> hull{};
    glm::vec3 position{0.f}, velocity{0.f};
    float heading{}, bank{}, pitch{}, fold{}; // fold runs 0..1 after the last marked chamber pops.
    glm::vec3 anchor{0.f};
    int pilot{-1}; // Index into Encounter::pilots for airframes under pilot control.
};

struct Pilot {
    State flight{};
    Input input{};
    Maneuver maneuver{};
    int think{}, shoot{}, salvos{}, flares{};
};

struct Crew {
    bool active{}, umbrella{};
    glm::vec3 position{0.f}, velocity{0.f};
    float seconds{};
};

struct Projectile {
    bool active{}, glow{}, enemy{};
    Shot kind{};
    glm::vec3 position{0.f}, velocity{0.f};
    int target{-1};
    float age{};
    int ticks{}, decoy{-1};
    // Source socket at the instant of release. No collision or guidance uses this marker.
    struct Release {
        Jet jet{};
        int rack{}; // One-based. Zero for rounds without a socket.
    } release{};
};

struct Event {
    Cue cue{};
    glm::vec3 position{0.f};
    int subject{-1};
    float speed{}; // Normal speed at the moment fruit hits the surface.
};

struct Bottle {
    bool visible{}, floating{}, running{}, idle{};
    float seconds{}, fill{}; // Negative time during the sound lead-in.
    int count{}, mouthfuls{}, idleVariant{-1}, idleTicks{}, waitTicks{}, elapsed{};
};

struct Advisory {
    int target{-1}, chamber{-1}, ride{-1}; // Indices. ride is a player missile in the shots pool.
    glm::vec3 aim{0.f}, lead{0.f}, impact{0.f}, waypoint{0.f};
    bool hasLead{}, hasImpact{}, incoming{};
    float distance{}, impactSeconds{};
    int gate{};
    float releaseIn{}, crossTrack{}; // Seconds to the release point and metres right of track.
    bool dropSolution{}, inBasket{}, obstructed{};
};

struct Route {
    // Serialized by ordinal. Append new approaches after existing ones.
    enum class Phase { none, trail, tail, flock, tank, fork, lakes, marsh, city, arrived,
                       sweep, outer, breakAway, rack, lines, wide, tight, inlet, bay,
                       form, bank, display, highPass, lowPass, join, trim,
                       search, echoFork, north, south, raceNorth, raceSouth,
                       refillNorth, refillSouth, wakeNorth, wakeSouth, deep };
    Phase phase{};
    int station{}, signalTicks{};
    bool high{true}, tracking{}, heard{};
    float signal{};
    glm::vec3 alternate{0.f};
};

struct Encounter {
    bool campaign{}, sparring{};
    int mission{}; // One-based campaign number, zero in Free Flight and the Practice Range.
    float reveal{}; // Big Peel is fully surfaced at 1.
    Beat beat{};
    Result result{};
    Reason reason{};
    Difficulty difficulty{Difficulty::regular};
    Stock stock{};
    Advisory hud{};
    Route route{};
    Bottle bottle{};
    std::array<Vessel, int(pool_sizes::vessels)> vessels{};
    std::array<Pilot, int(pool_sizes::pilots)> pilots{};
    std::array<Projectile, int(pool_sizes::shots)> shots{};
    std::array<Crew, int(pool_sizes::crew)> crew{};
    std::array<Event, int(pool_sizes::events)> events{};
    int eventCount{}; // One tick. Consume events[0..eventCount) immediately after combat().
    std::uint64_t ticks{};
    int beatTicks{}, score{}, hits{}, popped{}, sinceHit{}, medals{}; // Medal bits finish, clean, secret.
    float secondsLeft{};
    int provoked{}, respawn{}, impacts{};
    bool returning{};
    bool clean{true}, secret{}, tanker{};
    glm::vec3 juiceBox{0.f};
};

struct Terrain {
    // Optional absolute east/south height and swept clearance queries for AI.
    float (*height)(float east, float south){};
    bool (*blocked)(glm::vec3 start, glm::vec3 end, float radius){};
    float (*wave)(glm::vec2 absolute, double seconds){};
};

// All positions other than terrain queries are local. wetFeet starts a checkpoint at
// origin zero, preserving the selected jet and control mode. A full in-memory checkpoint
// copies State, Encounter and the host's origin offset without a separate serializer.
// Signed distance in metres to the nearest side of the training box. Negative outside.
float rangeMargin(glm::vec3 absolute);
Encounter wetFeet(State& player, Beat from = Beat::departure);
Stock loadout(Jet jet);
glm::vec3 serviceLane(glm::vec3 tanker, float heading);
Encounter practice(Jet jet = Jet::tangent, bool sparring = false);
void combat(Encounter& fight, State& player, const CombatInput& input,
            const Environment& world = {}, const Terrain& terrain = {});
glm::vec3 center(const Vessel& vessel, const Chamber& chamber);
float radius(const Chamber& chamber);
void shift(Encounter& fight, glm::vec3 delta); // Subtract the same vector as State::position.
} // namespace sim
